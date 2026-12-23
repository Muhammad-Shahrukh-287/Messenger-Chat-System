// User.h
#pragma once

#include <string>

namespace mcs {

class User {
public:
    User() = default;
    User(std::string id, std::string displayName, std::string salt = {}, std::string passwordHash = {})
        : id_(std::move(id)), displayName_(std::move(displayName)),
          salt_(std::move(salt)), passwordHash_(std::move(passwordHash)) {}

    const std::string& id() const { return id_; }
    const std::string& displayName() const { return displayName_; }
    const std::string& salt() const { return salt_; }
    const std::string& passwordHash() const { return passwordHash_; }
    bool online() const { return online_; }

    void setDisplayName(const std::string& n) { displayName_ = n; }
    void setCredentials(const std::string& salt, const std::string& hash) { salt_ = salt; passwordHash_ = hash; }
    void setOnline(bool on) { online_ = on; }

    // Prototype IDs look like USER101: "USER" followed by 3 digits.
    static bool isValidId(const std::string& id) {
        if (id.size() != 7 || id.compare(0, 4, "USER") != 0) return false;
        for (std::size_t i = 4; i < 7; ++i)
            if (id[i] < '0' || id[i] > '9') return false;
        return true;
    }

    std::string initials() const {
        // "Ali Khan" -> "AK", "USER101" -> "01"
        std::string out;
        bool take = true;
        for (char c : displayName_) {
            if (c == ' ') { take = true; continue; }
            if (take && out.size() < 2) { out += static_cast<char>(c >= 'a' && c <= 'z' ? c - 32 : c); }
            take = false;
        }
        return out.empty() ? id_.substr(id_.size() - 2) : out;
    }

private:
    std::string id_;
    std::string displayName_;
    std::string salt_;
    std::string passwordHash_;
    bool online_ = false;
};

} // namespace mcs
