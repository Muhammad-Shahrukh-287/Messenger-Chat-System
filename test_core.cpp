// Unit tests for the hand-written data structures, algorithms and file handling.
// No framework needed: each CHECK prints on failure and the exit code is the failure count.

#include "core/ChatStore.h"
#include "core/DoublyLinkedList.h"
#include "core/DynamicArray.h"
#include "core/FileHandler.h"
#include "core/Reports.h"
#include "core/Stack.h"
#include "core/UndoAction.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

using namespace mcs;

static int g_fail = 0, g_pass = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (cond) ++g_pass;                                                      \
        else { ++g_fail; std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

template <typename T>
static std::string forward(const DoublyLinkedList<T>& l) {
    std::string s;
    l.forEach([&](const T& v) { s += std::to_string(v) + ","; });
    return s;
}
template <typename T>
static std::string backward(const DoublyLinkedList<T>& l) {
    std::string s;
    l.forEachReverse([&](const T& v) { s += std::to_string(v) + ","; });
    return s;
}

static MessagePtr msg(std::uint64_t id, const char* from, const char* to, const char* text, std::int64_t ts = 0) {
    return std::make_unique<TextMessage>(id, from, to, text, ts ? ts : 1700000000000LL + std::int64_t(id) * 60000);
}

static void testLinkedList() {
    std::puts("DoublyLinkedList");
    DoublyLinkedList<int> l;
    CHECK(l.empty() && !l.head() && !l.tail());
    l.pushBack(2); l.pushBack(3); l.pushFront(1);
    CHECK(forward(l) == "1,2,3,");
    CHECK(backward(l) == "3,2,1,");
    CHECK(l.size() == 3);

    // remove middle
    CHECK(l.removeNode(l.head()->next) == 2);
    CHECK(forward(l) == "1,3," && backward(l) == "3,1,");
    // remove head
    CHECK(l.removeNode(l.head()) == 1);
    CHECK(l.head() == l.tail() && l.head()->prev == nullptr && l.head()->next == nullptr);
    // remove only node
    CHECK(l.removeNode(l.head()) == 3);
    CHECK(l.empty() && !l.head() && !l.tail());

    // remove tail
    l.pushBack(1); l.pushBack(2); l.pushBack(3);
    CHECK(l.removeNode(l.tail()) == 3);
    CHECK(l.tail()->data == 2 && l.tail()->next == nullptr);

    // sorted insert: append is O(1) (0 nodes walked), middle insert walks back
    DoublyLinkedList<int> s;
    auto less = [](int a, int b) { return a < b; };
    for (int v : {10, 20, 30, 40}) s.insertSorted(v, less);
    CHECK(s.lastScanCount() == 0);
    s.insertSorted(25, less);
    CHECK(forward(s) == "10,20,25,30,40,");
    CHECK(s.lastScanCount() == 2);
    s.insertSorted(5, less);
    CHECK(s.head()->data == 5 && s.head()->prev == nullptr);
    CHECK(backward(s) == "40,30,25,20,10,5,");

    // search both directions
    CHECK(s.findFirst([](int v) { return v > 15; })->data == 20);
    CHECK(s.findLast([](int v) { return v < 26; })->data == 25);
    CHECK(s.findFirst([](int v) { return v == 999; }) == nullptr);
    CHECK(s.lastScanCount() == s.size());

    // move
    DoublyLinkedList<int> moved(std::move(s));
    CHECK(s.empty() && moved.size() == 6);
}

static void testStack() {
    std::puts("Stack");
    Stack<int> st;
    CHECK(st.empty());
    st.push(1); st.push(2); st.push(3);
    CHECK(st.peek() == 3 && st.size() == 3);
    CHECK(st.pop() == 3 && st.pop() == 2 && st.pop() == 1);
    CHECK(st.empty());
    bool threw = false;
    try { st.pop(); } catch (const std::underflow_error&) { threw = true; }
    CHECK(threw);

    Stack<int> capped(3);
    for (int i = 1; i <= 5; ++i) capped.push(i);
    CHECK(capped.size() == 3);
    std::string order;
    capped.forEachFromTop([&](int v) { order += std::to_string(v); });
    CHECK(order == "543");  // oldest (1, 2) were dropped from the bottom
}

static void testArrayAndSort() {
    std::puts("DynamicArray + mergeSort + linearSearch");
    DynamicArray<int> a;
    for (int i = 0; i < 100; ++i) a.push(i);
    CHECK(a.size() == 100 && a[99] == 99);
    a.removeAt(0);
    CHECK(a[0] == 1 && a.size() == 99);
    CHECK(linearSearch(a, [](int v) { return v == 50; }) == 49);
    CHECK(linearSearch(a, [](int v) { return v == -1; }) == -1);

    std::mt19937 rng(42);
    for (int round = 0; round < 50; ++round) {
        DynamicArray<int> r;
        std::vector<int> ref;
        const int n = int(rng() % 200);
        for (int i = 0; i < n; ++i) { int v = int(rng() % 50); r.push(v); ref.push_back(v); }
        mergeSort(r, [](int x, int y) { return x < y; });
        std::sort(ref.begin(), ref.end());
        bool same = true;
        for (int i = 0; i < n; ++i) same = same && r[std::size_t(i)] == ref[std::size_t(i)];
        CHECK(same);
    }

    // stability: equal keys keep their original order
    struct P { int key; int tag; };
    DynamicArray<P> ps;
    ps.push({2, 0}); ps.push({1, 1}); ps.push({2, 2}); ps.push({1, 3});
    mergeSort(ps, [](const P& x, const P& y) { return x.key < y.key; });
    CHECK(ps[0].tag == 1 && ps[1].tag == 3 && ps[2].tag == 0 && ps[3].tag == 2);

    DynamicArray<int> empty;
    CHECK(mergeSort(empty, [](int x, int y) { return x < y; }).comparisons == 0);
}

static void testMessagesAndConversation() {
    std::puts("Message / Conversation / ChatStore");
    TextMessage t(1, "USER101", "USER102", "hello", 1700000000000LL);
    std::string err;
    CHECK(!t.setContent("   ", 5, &err) && !err.empty() && t.content() == "hello");
    CHECK(!t.setContent(std::string(Message::kMaxLength + 1, 'x'), 5));
    CHECK(t.setContent("hi there", 5) && t.isEdited());
    CHECK(t.display().find("USER101: hi there") != std::string::npos);
    MessagePtr c = t.clone();  // polymorphic copy
    CHECK(c->kind() == MessageKind::Text && c->content() == "hi there");
    SystemMessage sys(2, "USER101", "USER102", "note", 1);
    CHECK(!sys.editable() && !sys.setContent("x", 1));
    const Message& base = sys;
    CHECK(base.display().rfind("--", 0) == 0);

    ChatStore store;
    store.addMessage(msg(1, "USER101", "USER102", "Assalam o Alaikum"));
    store.addMessage(msg(2, "USER102", "USER101", "Walaikum Assalam"));
    store.addMessage(msg(4, "USER101", "USER102", "How are you?"));
    store.addMessage(msg(3, "USER101", "USER103", "Hi Abdullah"));
    CHECK(store.conversationCount() == 2);
    CHECK(!store.addMessage(msg(2, "USER102", "USER101", "dup")));  // duplicate id rejected
    CHECK(store.nextId() == 5);

    Conversation* conv = store.find("USER102", "USER101");  // order-insensitive
    CHECK(conv && conv->size() == 3 && conv->other("USER101") == "USER102");

    // restore into the middle keeps ID order
    MessagePtr removed = conv->remove(2);
    CHECK(removed && conv->size() == 2);
    conv->add(std::move(removed));
    std::string ids;
    conv->messages().forEach([&](const MessagePtr& m) { ids += std::to_string(m->id()); });
    CHECK(ids == "124");

    AlgoStats st;
    auto hits = conv->search("ASSALAM", SearchField::Keyword, &st);
    CHECK(hits.size() == 2 && st.scanned == 3);
    CHECK(conv->search("user102", SearchField::Sender).size() == 1);
    CHECK(store.searchAll("USER101", "hi", SearchField::Keyword).size() == 1);
    CHECK(store.searchAll("USER102", "abdullah", SearchField::Keyword).size() == 0);  // not their chat

    DynamicArray<Conversation*> convs = store.conversationsFor("USER101");
    ChatStore::sortConversations(convs, ConversationSort::LatestActivity, "USER101");
    CHECK(convs[0]->other("USER101") == "USER102");  // message 4 is the newest
    ChatStore::sortConversations(convs, ConversationSort::Name, "USER101");
    CHECK(convs[0]->other("USER101") == "USER102" && convs[1]->other("USER101") == "USER103");
    ChatStore::sortConversations(convs, ConversationSort::MessageCount, "USER101");
    CHECK(convs[0]->size() == 3);

    CHECK(store.removeMessage(3) && store.find("USER101", "USER103")->size() == 0);
    CHECK(!store.removeMessage(3));

    UserReport r = buildReport(store, "USER101");
    CHECK(r.totalMessages == 3 && r.sent == 2 && r.received == 1);
    CHECK(r.topWords.size() > 0 && r.topWords[0].word == "assalam" && r.topWords[0].count == 2);
}

static void testUndoRecords() {
    std::puts("UndoAction on Stack");
    Stack<UndoAction> st(50);
    UndoAction send; send.type = UndoType::Send; send.messageId = 7; send.peer = "USER102";
    UndoAction edit; edit.type = UndoType::Edit; edit.messageId = 7; edit.previousContent = "old";
    UndoAction del; del.type = UndoType::Delete; del.messageId = 7;
    del.snapshot = std::shared_ptr<const Message>(msg(7, "USER101", "USER102", "keep me"));
    st.push(send); st.push(edit); st.push(del);
    UndoAction top = st.pop();
    CHECK(top.type == UndoType::Delete && top.snapshot && top.snapshot->content() == "keep me");
    CHECK(st.pop().previousContent == "old");
    CHECK(st.pop().type == UndoType::Send && st.empty());
    CHECK(del.describe().find("DELETE") == 0);
}

static void testFiles() {
    std::puts("FileHandler");
    CHECK(FileHandler::unescape(FileHandler::escape("a\tb\nc\\d\r")) == "a\tb\nc\\d\r");

    namespace fs = std::filesystem;
    fs::path dir = fs::temp_directory_path() / "mcs_test_files";
    fs::remove_all(dir);
    fs::create_directories(dir);

    ChatStore a;
    a.addMessage(msg(1, "USER101", "USER102", "line one\nline two\twith tab \\ backslash"));
    auto m2 = msg(2, "USER102", "USER101", "Urdu: \xD8\xB3\xD9\x84\xD8\xA7\xD9\x85");  // UTF-8 bytes
    m2->setEditedAt(99);
    m2->forceStatus(DeliveryStatus::Read);
    a.addMessage(std::move(m2));
    DynamicArray<KeyValue> meta;
    meta.push({"hash", "abc\tdef"});
    std::string err;
    CHECK(FileHandler::saveStore(dir / "store.dat", a, meta, &err));
    CHECK(!fs::exists(dir / "store.dat.tmp"));

    ChatStore b;
    DynamicArray<KeyValue> meta2;
    LoadReport rep;
    CHECK(FileHandler::loadStore(dir / "store.dat", b, &meta2, &rep, &err));
    CHECK(rep.loaded == 2 && rep.skipped == 0);
    CHECK(FileHandler::metaValue(meta2, "hash") == "abc\tdef");
    Message* l1 = b.findMessage(1);
    Message* l2 = b.findMessage(2);
    CHECK(l1 && l1->content() == "line one\nline two\twith tab \\ backslash");
    CHECK(l2 && l2->editedAt() == 99 && l2->status() == DeliveryStatus::Read);
    CHECK(l2 && l2->content() == "Urdu: \xD8\xB3\xD9\x84\xD8\xA7\xD9\x85");

    // corrupt lines are skipped, not fatal
    {
        std::FILE* f = std::fopen((dir / "bad.dat").string().c_str(), "wb");
        std::fputs("MCS-STORE 1\nM\tnot-a-number\t0\tUSER101\tUSER102\t1\t0\t0\tx\ngarbage\n"
                   "M\t5\t0\tUSER101\tUSER102\t1700000000000\t0\t0\tok\n", f);
        std::fclose(f);
    }
    ChatStore c;
    CHECK(FileHandler::loadStore(dir / "bad.dat", c, nullptr, &rep, &err));
    CHECK(rep.loaded == 1 && rep.skipped == 2);

    ChatStore d;
    CHECK(!FileHandler::loadStore(dir / "missing.dat", d, nullptr, &rep, &err) && !err.empty());

    DynamicArray<User> users;
    users.push(User("USER101", "Mansoor Rehman", "salt", "hash"));
    users.push(User("BADID", "x"));
    CHECK(FileHandler::saveUsers(dir / "users.dat", users, &err));
    DynamicArray<User> loaded;
    CHECK(FileHandler::loadUsers(dir / "users.dat", loaded, &err));
    CHECK(loaded.size() == 1 && loaded[0].displayName() == "Mansoor Rehman");  // invalid id filtered

    Conversation* conv = b.find("USER101", "USER102");
    CHECK(FileHandler::exportConversation(dir / "export.txt", *conv, "USER101", &err));
    CHECK(fs::file_size(dir / "export.txt") > 50);
    fs::remove_all(dir);
}

int main() {
    testLinkedList();
    testStack();
    testArrayAndSort();
    testMessagesAndConversation();
    testUndoRecords();
    testFiles();
    std::printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail;
}
