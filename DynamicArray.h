// DynamicArray.h
// Minimal growable array (stand-in for std::vector) plus the two algorithms
// named in the proposal: merge sort and linear search.
#pragma once

#include <cstddef>
#include <stdexcept>
#include <utility>

namespace mcs {

template <typename T>
class DynamicArray {
public:
    DynamicArray() = default;
    ~DynamicArray() { delete[] data_; }

    DynamicArray(const DynamicArray& o) { copyFrom(o); }
    DynamicArray& operator=(const DynamicArray& o) {
        if (this != &o) { delete[] data_; data_ = nullptr; size_ = cap_ = 0; copyFrom(o); }
        return *this;
    }
    DynamicArray(DynamicArray&& o) noexcept
        : data_(o.data_), size_(o.size_), cap_(o.cap_) { o.data_ = nullptr; o.size_ = o.cap_ = 0; }
    DynamicArray& operator=(DynamicArray&& o) noexcept {
        if (this != &o) {
            delete[] data_;
            data_ = o.data_; size_ = o.size_; cap_ = o.cap_;
            o.data_ = nullptr; o.size_ = o.cap_ = 0;
        }
        return *this;
    }

    // Amortised O(1): doubles the buffer when full.
    void push(T value) {
        if (size_ == cap_) grow(cap_ ? cap_ * 2 : 8);
        data_[size_++] = std::move(value);
    }

    // O(n): removes index i, shifting the rest left.
    void removeAt(std::size_t i) {
        if (i >= size_) throw std::out_of_range("removeAt");
        for (std::size_t k = i; k + 1 < size_; ++k) data_[k] = std::move(data_[k + 1]);
        --size_;
    }

    T& operator[](std::size_t i) { return data_[i]; }
    const T& operator[](std::size_t i) const { return data_[i]; }
    T& at(std::size_t i) { if (i >= size_) throw std::out_of_range("at"); return data_[i]; }

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    void clear() { size_ = 0; }
    T* begin() { return data_; }
    T* end() { return data_ + size_; }
    const T* begin() const { return data_; }
    const T* end() const { return data_ + size_; }

private:
    void grow(std::size_t newCap) {
        T* fresh = new T[newCap];
        for (std::size_t i = 0; i < size_; ++i) fresh[i] = std::move(data_[i]);
        delete[] data_;
        data_ = fresh;
        cap_ = newCap;
    }
    void copyFrom(const DynamicArray& o) {
        if (o.size_ == 0) return;
        grow(o.size_);
        for (std::size_t i = 0; i < o.size_; ++i) data_[i] = o.data_[i];
        size_ = o.size_;
    }

    T* data_ = nullptr;
    std::size_t size_ = 0;
    std::size_t cap_ = 0;
};

// Counters filled in by the algorithms so the GUI can report their cost.
struct AlgoStats {
    std::size_t comparisons = 0;
    std::size_t scanned = 0;
};

namespace detail {
template <typename T, typename Less>
void mergeSortRange(T* a, T* tmp, std::size_t lo, std::size_t hi, Less& less, AlgoStats& st) {
    if (hi - lo < 2) return;
    std::size_t mid = lo + (hi - lo) / 2;
    mergeSortRange(a, tmp, lo, mid, less, st);
    mergeSortRange(a, tmp, mid, hi, less, st);
    // Merge the two sorted halves. Taking from the left on ties keeps it stable.
    std::size_t i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        ++st.comparisons;
        if (less(a[j], a[i])) tmp[k++] = std::move(a[j++]);
        else                  tmp[k++] = std::move(a[i++]);
    }
    while (i < mid) tmp[k++] = std::move(a[i++]);
    while (j < hi)  tmp[k++] = std::move(a[j++]);
    for (std::size_t x = lo; x < hi; ++x) a[x] = std::move(tmp[x]);
}
} // namespace detail

// Stable merge sort, O(n log n) time, O(n) extra space.
template <typename T, typename Less>
AlgoStats mergeSort(DynamicArray<T>& arr, Less less) {
    AlgoStats st;
    if (arr.size() < 2) return st;
    T* tmp = new T[arr.size()];
    detail::mergeSortRange(arr.begin(), tmp, 0, arr.size(), less, st);
    delete[] tmp;
    return st;
}

// Linear search over an array: index of first match or -1. O(n).
template <typename T, typename Pred>
long linearSearch(const DynamicArray<T>& arr, Pred pred, AlgoStats* st = nullptr) {
    for (std::size_t i = 0; i < arr.size(); ++i) {
        if (st) ++st->scanned;
        if (pred(arr[i])) return static_cast<long>(i);
    }
    return -1;
}

} // namespace mcs
