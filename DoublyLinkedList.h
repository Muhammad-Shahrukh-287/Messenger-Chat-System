// DoublyLinkedList.h
// Hand-written doubly linked list used to store the chat history of every
// conversation. No std::list is used: every link is managed by hand so the
// pointer manipulation is visible (this is the point of the DSA lab).
#pragma once

#include <cstddef>
#include <utility>

namespace mcs {

// A single link in the chain: one value plus pointers both ways.
template <typename T>
struct Node {
    T data;
    Node* prev = nullptr;
    Node* next = nullptr;
    explicit Node(T value) : data(std::move(value)) {}
};

template <typename T>
class DoublyLinkedList {
public:
    DoublyLinkedList() = default;
    ~DoublyLinkedList() { clear(); }

    DoublyLinkedList(const DoublyLinkedList&) = delete;
    DoublyLinkedList& operator=(const DoublyLinkedList&) = delete;

    DoublyLinkedList(DoublyLinkedList&& other) noexcept { steal(other); }
    DoublyLinkedList& operator=(DoublyLinkedList&& other) noexcept {
        if (this != &other) { clear(); steal(other); }
        return *this;
    }

    Node<T>* head() const { return head_; }
    Node<T>* tail() const { return tail_; }
    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

    // Number of nodes visited by the last search / sorted insert.
    // The DSA inspector panel shows this so the cost of each operation is visible.
    std::size_t lastScanCount() const { return lastScan_; }

    // O(1): append at the tail.
    Node<T>* pushBack(T value) {
        Node<T>* n = new Node<T>(std::move(value));
        n->prev = tail_;
        if (tail_) tail_->next = n; else head_ = n;
        tail_ = n;
        ++size_;
        lastScan_ = 0;
        return n;
    }

    // O(1): prepend at the head.
    Node<T>* pushFront(T value) {
        Node<T>* n = new Node<T>(std::move(value));
        n->next = head_;
        if (head_) head_->prev = n; else tail_ = n;
        head_ = n;
        ++size_;
        lastScan_ = 0;
        return n;
    }

    // O(1): insert directly after `pos`. A null `pos` inserts at the front.
    Node<T>* insertAfter(Node<T>* pos, T value) {
        if (!pos) return pushFront(std::move(value));
        if (pos == tail_) return pushBack(std::move(value));
        Node<T>* n = new Node<T>(std::move(value));
        n->prev = pos;
        n->next = pos->next;
        pos->next->prev = n;
        pos->next = n;
        ++size_;
        return n;
    }

    // Keeps the list ordered. Walks backwards from the tail because chat
    // messages almost always arrive in order, so this is O(1) in the common
    // case and O(n) only when an old message is restored (undo of a delete).
    template <typename Less>
    Node<T>* insertSorted(T value, Less less) {
        std::size_t scanned = 0;
        Node<T>* cur = tail_;
        while (cur && less(value, cur->data)) {
            cur = cur->prev;
            ++scanned;
        }
        Node<T>* n = insertAfter(cur, std::move(value));
        lastScan_ = scanned;
        return n;
    }

    // O(1): unlink a node we already hold and give its value back.
    // Handles the four cases: only node, head, tail, middle.
    T removeNode(Node<T>* n) {
        if (n->prev) n->prev->next = n->next; else head_ = n->next;
        if (n->next) n->next->prev = n->prev; else tail_ = n->prev;
        T value = std::move(n->data);
        delete n;
        --size_;
        return value;
    }

    // Linear search, head to tail. O(n).
    template <typename Pred>
    Node<T>* findFirst(Pred pred) const {
        std::size_t scanned = 0;
        for (Node<T>* cur = head_; cur; cur = cur->next) {
            ++scanned;
            if (pred(cur->data)) { lastScan_ = scanned; return cur; }
        }
        lastScan_ = scanned;
        return nullptr;
    }

    // Linear search, tail to head (finds the most recent match first). O(n).
    template <typename Pred>
    Node<T>* findLast(Pred pred) const {
        std::size_t scanned = 0;
        for (Node<T>* cur = tail_; cur; cur = cur->prev) {
            ++scanned;
            if (pred(cur->data)) { lastScan_ = scanned; return cur; }
        }
        lastScan_ = scanned;
        return nullptr;
    }

    // Forward traversal.
    template <typename F>
    void forEach(F f) const {
        for (Node<T>* cur = head_; cur; cur = cur->next) f(cur->data);
    }

    // Backward traversal (uses the prev links).
    template <typename F>
    void forEachReverse(F f) const {
        for (Node<T>* cur = tail_; cur; cur = cur->prev) f(cur->data);
    }

    void clear() {
        Node<T>* cur = head_;
        while (cur) {
            Node<T>* next = cur->next;
            delete cur;
            cur = next;
        }
        head_ = tail_ = nullptr;
        size_ = 0;
    }

private:
    void steal(DoublyLinkedList& o) {
        head_ = o.head_; tail_ = o.tail_; size_ = o.size_;
        o.head_ = o.tail_ = nullptr; o.size_ = 0;
    }

    Node<T>* head_ = nullptr;
    Node<T>* tail_ = nullptr;
    std::size_t size_ = 0;
    mutable std::size_t lastScan_ = 0;
};

} // namespace mcs
