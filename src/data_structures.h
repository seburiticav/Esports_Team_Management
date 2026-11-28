#ifndef ESPORTS_DATA_STRUCTURES_H
#define ESPORTS_DATA_STRUCTURES_H

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

template <typename T>
class DynamicArray {
public:
    explicit DynamicArray(int capacity = 8)
        : capacity_(checkedCapacity(capacity)), data_(new T[capacity_])
    {
    }

    DynamicArray(const DynamicArray& other)
        : capacity_(other.capacity_), size_(other.size_), data_(new T[capacity_])
    {
        for (int index = 0; index < size_; ++index) {
            data_[index] = other.data_[index];
        }
    }

    DynamicArray& operator=(const DynamicArray& other)
    {
        if (this == &other) return *this;

        T* replacement = new T[other.capacity_];
        for (int index = 0; index < other.size_; ++index) {
            replacement[index] = other.data_[index];
        }
        delete[] data_;
        data_ = replacement;
        capacity_ = other.capacity_;
        size_ = other.size_;
        return *this;
    }

    ~DynamicArray()
    {
        delete[] data_;
    }

    void pushBack(const T& value)
    {
        if (size_ == capacity_) grow();
        data_[size_++] = value;
    }

    void removeAt(int index)
    {
        if (index < 0 || index >= size_) {
            throw std::out_of_range("dynamic array index out of range");
        }
        for (int position = index; position + 1 < size_; ++position) {
            data_[position] = data_[position + 1];
        }
        --size_;
    }

    void clear() { size_ = 0; }

    T& operator[](int index)
    {
        checkIndex(index);
        return data_[index];
    }

    const T& operator[](int index) const
    {
        checkIndex(index);
        return data_[index];
    }

    int size() const { return size_; }
    bool empty() const { return size_ == 0; }

private:
    static int checkedCapacity(int capacity)
    {
        if (capacity <= 0) {
            throw std::invalid_argument("dynamic array capacity must be positive");
        }
        return capacity;
    }

    void checkIndex(int index) const
    {
        if (index < 0 || index >= size_) {
            throw std::out_of_range("dynamic array index out of range");
        }
    }

    void grow()
    {
        const int newCapacity = capacity_ * 2;
        T* replacement = new T[newCapacity];
        for (int index = 0; index < size_; ++index) {
            replacement[index] = data_[index];
        }
        delete[] data_;
        data_ = replacement;
        capacity_ = newCapacity;
    }

    int capacity_ = 0;
    int size_ = 0;
    T* data_ = nullptr;
};

template <typename T>
class Stack {
public:
    void push(const T& value) { items_.pushBack(value); }

    T pop()
    {
        if (empty()) throw std::runtime_error("stack is empty");
        T value = top();
        items_.removeAt(items_.size() - 1);
        return value;
    }

    T& top()
    {
        if (empty()) throw std::runtime_error("stack is empty");
        return items_[items_.size() - 1];
    }

    const T& top() const
    {
        if (empty()) throw std::runtime_error("stack is empty");
        return items_[items_.size() - 1];
    }

    bool empty() const { return items_.empty(); }
    int size() const { return items_.size(); }
    void clear() { items_.clear(); }

private:
    DynamicArray<T> items_;
};

template <typename T>
class Queue {
    struct Node {
        explicit Node(const T& value) : value(value) {}
        T value;
        Node* next = nullptr;
    };

public:
    Queue() = default;
    Queue(const Queue&) = delete;
    Queue& operator=(const Queue&) = delete;

    ~Queue()
    {
        clear();
    }

    void enqueue(const T& value)
    {
        Node* node = new Node(value);
        if (tail_) {
            tail_->next = node;
        } else {
            head_ = node;
        }
        tail_ = node;
        ++size_;
    }

    T dequeue()
    {
        if (empty()) throw std::runtime_error("queue is empty");
        Node* node = head_;
        T value = node->value;
        head_ = node->next;
        if (!head_) tail_ = nullptr;
        delete node;
        --size_;
        return value;
    }

    const T& front() const
    {
        if (empty()) throw std::runtime_error("queue is empty");
        return head_->value;
    }

    void clear()
    {
        while (head_) {
            Node* next = head_->next;
            delete head_;
            head_ = next;
        }
        tail_ = nullptr;
        size_ = 0;
    }

    bool empty() const { return head_ == nullptr; }
    int size() const { return size_; }

private:
    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    int size_ = 0;
};

template <typename T>
class CircularQueue {
public:
    explicit CircularQueue(int capacity = 5)
        : capacity_(checkedCapacity(capacity)), data_(new T[capacity_])
    {
    }

    CircularQueue(const CircularQueue& other)
        : capacity_(other.capacity_), head_(other.head_), size_(other.size_),
          data_(new T[capacity_])
    {
        for (int index = 0; index < capacity_; ++index) {
            data_[index] = other.data_[index];
        }
    }

    CircularQueue& operator=(const CircularQueue& other)
    {
        if (this == &other) return *this;

        T* replacement = new T[other.capacity_];
        for (int index = 0; index < other.capacity_; ++index) {
            replacement[index] = other.data_[index];
        }
        delete[] data_;
        data_ = replacement;
        capacity_ = other.capacity_;
        head_ = other.head_;
        size_ = other.size_;
        return *this;
    }

    ~CircularQueue()
    {
        delete[] data_;
    }

    void enqueue(const T& value)
    {
        if (full()) {
            data_[head_] = value;
            head_ = (head_ + 1) % capacity_;
            return;
        }
        data_[(head_ + size_) % capacity_] = value;
        ++size_;
    }

    const T& at(int index) const
    {
        if (index < 0 || index >= size_) {
            throw std::out_of_range("circular queue index out of range");
        }
        return data_[(head_ + index) % capacity_];
    }

    bool empty() const { return size_ == 0; }
    bool full() const { return size_ == capacity_; }
    int size() const { return size_; }
    int capacity() const { return capacity_; }

private:
    static int checkedCapacity(int capacity)
    {
        if (capacity <= 0) {
            throw std::invalid_argument("circular queue capacity must be positive");
        }
        return capacity;
    }

    int capacity_ = 0;
    int head_ = 0;
    int size_ = 0;
    T* data_ = nullptr;
};

template <typename T, typename Compare>
class PriorityQueue {
public:
    explicit PriorityQueue(Compare compare = Compare())
        : compare_(compare)
    {
    }

    void push(const T& value)
    {
        heap_.pushBack(value);
        siftUp(heap_.size() - 1);
    }

    T pop()
    {
        if (empty()) throw std::runtime_error("priority queue is empty");
        T value = heap_[0];
        heap_[0] = heap_[heap_.size() - 1];
        heap_.removeAt(heap_.size() - 1);
        if (!empty()) siftDown(0);
        return value;
    }

    bool empty() const { return heap_.empty(); }
    int size() const { return heap_.size(); }

private:
    void siftUp(int index)
    {
        while (index > 0) {
            const int parent = (index - 1) / 2;
            if (!compare_(heap_[index], heap_[parent])) break;
            T value = heap_[index];
            heap_[index] = heap_[parent];
            heap_[parent] = value;
            index = parent;
        }
    }

    void siftDown(int index)
    {
        while (true) {
            const int left = 2 * index + 1;
            const int right = left + 1;
            int highest = index;
            if (left < heap_.size() && compare_(heap_[left], heap_[highest])) {
                highest = left;
            }
            if (right < heap_.size() && compare_(heap_[right], heap_[highest])) {
                highest = right;
            }
            if (highest == index) break;
            T value = heap_[index];
            heap_[index] = heap_[highest];
            heap_[highest] = value;
            index = highest;
        }
    }

    DynamicArray<T> heap_;
    Compare compare_;
};

template <typename Key, typename Value, typename Hash = std::hash<Key>,
          typename KeyEqual = std::equal_to<Key>>
class HashTable {
    enum class SlotState { Empty, Occupied, Deleted };

    struct Slot {
        std::optional<Key> key;
        std::optional<Value> value;
        SlotState state = SlotState::Empty;
    };

public:
    explicit HashTable(int initialCapacity = 17, Hash hash = Hash(),
                       KeyEqual keyEqual = KeyEqual())
        : slots_(nextPrime(initialCapacity)), hash_(hash), keyEqual_(keyEqual)
    {
        initializeSlots(slots_, nextPrime(initialCapacity));
    }

    bool insert(const Key& key, const Value& value)
    {
        const int existing = findIndex(key);
        if (existing >= 0) {
            slots_[existing].value = value;
            return false;
        }

        if ((size_ + deleted_ + 1) * 2 >= slots_.size()) {
            rehash(nextPrime(slots_.size() * 2));
        }

        const int capacity = slots_.size();
        const std::size_t start = hash_(key) % static_cast<std::size_t>(capacity);
        int firstDeleted = -1;
        for (int probe = 0; probe < capacity; ++probe) {
            const int index = probeIndex(start, probe, capacity);
            Slot& slot = slots_[index];
            if (slot.state == SlotState::Deleted) {
                if (firstDeleted < 0) firstDeleted = index;
                continue;
            }
            if (slot.state == SlotState::Empty) {
                const int targetIndex = firstDeleted >= 0 ? firstDeleted : index;
                Slot& target = slots_[targetIndex];
                target.key = key;
                target.value = value;
                target.state = SlotState::Occupied;
                ++size_;
                if (firstDeleted >= 0) --deleted_;
                return true;
            }
        }

        if (firstDeleted >= 0) {
            Slot& target = slots_[firstDeleted];
            target.key = key;
            target.value = value;
            target.state = SlotState::Occupied;
            ++size_;
            --deleted_;
            return true;
        }

        rehash(nextPrime(capacity * 2));
        return insert(key, value);
    }

    Value* find(const Key& key)
    {
        const int index = findIndex(key);
        return index < 0 ? nullptr : &*slots_[index].value;
    }

    const Value* find(const Key& key) const
    {
        const int index = findIndex(key);
        return index < 0 ? nullptr : &*slots_[index].value;
    }

    bool contains(const Key& key) const { return findIndex(key) >= 0; }

    bool erase(const Key& key)
    {
        const int index = findIndex(key);
        if (index < 0) return false;
        Slot& slot = slots_[index];
        slot.key.reset();
        slot.value.reset();
        slot.state = SlotState::Deleted;
        --size_;
        ++deleted_;
        return true;
    }

    void clear()
    {
        const int capacity = slots_.size();
        slots_.clear();
        initializeSlots(slots_, capacity);
        size_ = 0;
        deleted_ = 0;
    }

    bool empty() const { return size_ == 0; }
    int size() const { return size_; }

private:
    static int nextPrime(int value)
    {
        if (value < 3) value = 3;
        if (value % 2 == 0) ++value;
        while (true) {
            bool prime = true;
            for (int divisor = 3; divisor * divisor <= value; divisor += 2) {
                if (value % divisor == 0) {
                    prime = false;
                    break;
                }
            }
            if (prime) return value;
            value += 2;
        }
    }

    static int probeIndex(std::size_t start, int probe, int capacity)
    {
        const std::size_t offset =
            static_cast<std::size_t>(probe) * static_cast<std::size_t>(probe);
        return static_cast<int>((start + offset) % static_cast<std::size_t>(capacity));
    }

    static void initializeSlots(DynamicArray<Slot>& bucketArray, int capacity)
    {
        for (int index = 0; index < capacity; ++index) {
            bucketArray.pushBack(Slot{});
        }
    }

    int findIndex(const Key& key) const
    {
        const int capacity = slots_.size();
        if (capacity == 0) return -1;
        const std::size_t start = hash_(key) % static_cast<std::size_t>(capacity);
        for (int probe = 0; probe < capacity; ++probe) {
            const int index = probeIndex(start, probe, capacity);
            const Slot& slot = slots_[index];
            if (slot.state == SlotState::Empty) return -1;
            if (slot.state == SlotState::Occupied
                && keyEqual_(*slot.key, key)) {
                return index;
            }
        }
        return -1;
    }

    void rehash(int newCapacity)
    {
        DynamicArray<Slot> replacement(newCapacity);
        for (int index = 0; index < newCapacity; ++index) {
            replacement.pushBack(Slot{});
        }
        const int capacity = replacement.size();
        for (int index = 0; index < slots_.size(); ++index) {
            const Slot& old = slots_[index];
            if (old.state != SlotState::Occupied) continue;

            const std::size_t start =
                hash_(*old.key) % static_cast<std::size_t>(capacity);
            bool placed = false;
            for (int probe = 0; probe < capacity; ++probe) {
                Slot& target = replacement[probeIndex(start, probe, capacity)];
                if (target.state != SlotState::Empty) continue;
                target = old;
                placed = true;
                break;
            }
            if (!placed) throw std::length_error("hash table capacity exhausted");
        }
        slots_ = replacement;
        deleted_ = 0;
    }

    DynamicArray<Slot> slots_;
    int size_ = 0;
    int deleted_ = 0;
    Hash hash_;
    KeyEqual keyEqual_;
};

template <typename Value, typename Hash = std::hash<Value>,
          typename ValueEqual = std::equal_to<Value>>
class HashSet {
public:
    bool insert(const Value& value) { return values_.insert(value, true); }
    bool contains(const Value& value) const { return values_.contains(value); }
    bool erase(const Value& value) { return values_.erase(value); }
    void clear() { values_.clear(); }
    bool empty() const { return values_.empty(); }
    int size() const { return values_.size(); }

private:
    HashTable<Value, bool, Hash, ValueEqual> values_;
};

template <typename T>
class SparseMatrix {
public:
    void set(int row, int column, const T& value)
    {
        if (row < 0 || column < 0) {
            throw std::invalid_argument("sparse matrix indices must be non-negative");
        }
        const auto key = std::make_pair(row, column);
        if (value == T{}) {
            entries_.erase(key);
        } else {
            entries_[key] = value;
        }
    }

    const T* get(int row, int column) const
    {
        const auto entry = entries_.find(std::make_pair(row, column));
        return entry == entries_.end() ? nullptr : &entry->second;
    }

    std::vector<int> rowsInColumn(int column) const
    {
        std::vector<int> rows;
        for (const auto& entry : entries_) {
            if (entry.first.second == column) rows.push_back(entry.first.first);
        }
        return rows;
    }

    int nonZeroCount() const { return static_cast<int>(entries_.size()); }
    void clear() { entries_.clear(); }

private:
    std::map<std::pair<int, int>, T> entries_;
};

template <typename T, typename Combine>
class SegmentTree {
public:
    SegmentTree(const std::vector<T>& values, const T& identity,
                Combine combine = Combine())
        : size_(static_cast<int>(values.size())), identity_(identity),
          combine_(combine)
    {
        while (capacity_ < size_) capacity_ *= 2;
        tree_.assign(static_cast<std::size_t>(capacity_ * 2), identity_);
        for (int index = 0; index < size_; ++index) {
            tree_[static_cast<std::size_t>(capacity_ + index)] =
                values[static_cast<std::size_t>(index)];
        }
        for (int index = capacity_ - 1; index > 0; --index) {
            tree_[static_cast<std::size_t>(index)] =
                combine_(tree_[static_cast<std::size_t>(index * 2)],
                         tree_[static_cast<std::size_t>(index * 2 + 1)]);
        }
    }

    T query(int begin, int end) const
    {
        if (begin < 0 || end < begin || end > size_) {
            throw std::out_of_range("segment tree query range out of bounds");
        }

        int left = begin + capacity_;
        int right = end + capacity_;
        T leftResult = identity_;
        T rightResult = identity_;
        while (left < right) {
            if (left % 2 != 0) {
                leftResult = combine_(
                    leftResult, tree_[static_cast<std::size_t>(left++)]);
            }
            if (right % 2 != 0) {
                rightResult = combine_(
                    tree_[static_cast<std::size_t>(--right)], rightResult);
            }
            left /= 2;
            right /= 2;
        }
        return combine_(leftResult, rightResult);
    }

    int size() const { return size_; }

private:
    int size_ = 0;
    int capacity_ = 1;
    T identity_;
    Combine combine_;
    std::vector<T> tree_;
};

class Trie {
    struct Node {
        std::map<unsigned char, std::unique_ptr<Node>> children;
        bool terminal = false;
        std::string displayValue;
    };

public:
    void insert(const std::string& key, const std::string& displayValue)
    {
        if (key.empty()) return;
        Node* node = &root_;
        for (unsigned char character : key) {
            auto& child = node->children[character];
            if (!child) child = std::make_unique<Node>();
            node = child.get();
        }
        if (!node->terminal) ++size_;
        node->terminal = true;
        node->displayValue = displayValue;
    }

    bool containsPrefix(const std::string& prefix) const
    {
        return findNode(prefix) != nullptr;
    }

    std::vector<std::string> complete(const std::string& prefix,
                                      int limit = 10) const
    {
        std::vector<std::string> results;
        if (limit <= 0) return results;
        const Node* node = findNode(prefix);
        if (!node) return results;
        collect(*node, limit, results);
        return results;
    }

    void clear()
    {
        root_ = Node{};
        size_ = 0;
    }

    int size() const { return size_; }

private:
    const Node* findNode(const std::string& prefix) const
    {
        const Node* node = &root_;
        for (unsigned char character : prefix) {
            const auto child = node->children.find(character);
            if (child == node->children.end()) return nullptr;
            node = child->second.get();
        }
        return node;
    }

    static void collect(const Node& node, int limit,
                        std::vector<std::string>& results)
    {
        if (node.terminal) {
            results.push_back(node.displayValue);
            if (static_cast<int>(results.size()) >= limit) return;
        }
        for (const auto& child : node.children) {
            collect(*child.second, limit, results);
            if (static_cast<int>(results.size()) >= limit) return;
        }
    }

    Node root_;
    int size_ = 0;
};

#endif
