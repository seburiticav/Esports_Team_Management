#include "data_structures.h"

#include <iostream>
#include <stdexcept>

namespace {
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

struct PriorityEntry {
    int priority;
    int insertionOrder;
};

struct HigherPriority {
    bool operator()(const PriorityEntry& left, const PriorityEntry& right) const
    {
        if (left.priority != right.priority) return left.priority > right.priority;
        return left.insertionOrder < right.insertionOrder;
    }
};

struct ConstantHash {
    std::size_t operator()(int) const { return 1; }
};

struct RangeStats {
    int kills = 0;
    int deaths = 0;
    int assists = 0;
};

struct AddRangeStats {
    RangeStats operator()(const RangeStats& left,
                          const RangeStats& right) const
    {
        return {left.kills + right.kills,
                left.deaths + right.deaths,
                left.assists + right.assists};
    }
};

void testDynamicArray()
{
    DynamicArray<int> values;
    for (int value = 0; value < 20; ++value) values.pushBack(value);
    require(values.size() == 20 && values[19] == 19,
            "dynamic array growth failed");
    values.removeAt(0);
    require(values.size() == 19 && values[0] == 1,
            "dynamic array removal failed");
}

void testStack()
{
    Stack<int> values;
    values.push(1);
    values.push(2);
    require(values.top() == 2 && values.pop() == 2 && values.pop() == 1,
            "stack is not LIFO");
    require(values.empty(), "stack should be empty");
}

void testQueue()
{
    Queue<int> values;
    values.enqueue(1);
    values.enqueue(2);
    require(values.front() == 1 && values.dequeue() == 1 && values.dequeue() == 2,
            "queue is not FIFO");
    values.enqueue(3);
    values.clear();
    require(values.empty() && values.size() == 0, "queue clear failed");
}

void testPriorityQueue()
{
    PriorityQueue<PriorityEntry, HigherPriority> values;
    values.push({3, 0});
    values.push({8, 1});
    values.push({8, 2});
    require(values.pop().insertionOrder == 1
                && values.pop().insertionOrder == 2
                && values.pop().priority == 3,
            "priority queue ordering or tie stability failed");
    require(values.empty(), "priority queue should be empty");
}

void testCircularQueue()
{
    CircularQueue<int> values(5);
    for (int value = 1; value <= 7; ++value) values.enqueue(value);
    require(values.size() == 5 && values.at(0) == 3 && values.at(4) == 7,
            "circular queue did not retain the newest values");
}

void testHashTable()
{
    HashTable<int, int, ConstantHash> values(5);
    for (int value = 0; value < 60; ++value) {
        require(values.insert(value, value * 10),
                "hash table should insert a new key");
    }
    require(values.size() == 60, "hash table size failed after rehashing");
    for (int value = 0; value < 60; ++value) {
        const int* stored = values.find(value);
        require(stored && *stored == value * 10,
                "hash table collision lookup failed");
    }
    require(!values.insert(10, 999) && *values.find(10) == 999,
            "hash table should update an existing key");
    require(values.erase(10) && !values.contains(10),
            "hash table deletion failed");
    require(values.insert(70, 700) && *values.find(70) == 700,
            "hash table failed to reuse a deleted slot");
    values.clear();
    require(values.empty() && values.size() == 0,
            "hash table clear failed");
}

void testHashSet()
{
    HashSet<int> champions;
    require(champions.insert(266) && !champions.insert(266),
            "hash set should contain unique values");
    require(champions.contains(266) && champions.erase(266)
                && !champions.contains(266),
            "hash set lookup or deletion failed");
}

void testSparseMatrix()
{
    SparseMatrix<int> masteries;
    masteries.set(1, 266, 12000);
    masteries.set(2, 266, 0);
    masteries.set(2, 103, 5000);
    const int* points = masteries.get(1, 266);
    require(points && *points == 12000 && !masteries.get(2, 266),
            "sparse matrix lookup or zero removal failed");
    const std::vector<int> accounts = masteries.rowsInColumn(266);
    require(accounts.size() == 1 && accounts[0] == 1
                && masteries.nonZeroCount() == 2,
            "sparse matrix column lookup failed");
}

void testSegmentTree()
{
    const std::vector<RangeStats> matches = {
        {4, 2, 7}, {1, 5, 3}, {8, 1, 4}, {2, 0, 9}
    };
    const SegmentTree<RangeStats, AddRangeStats> tree(
        matches, RangeStats{}, AddRangeStats{});
    const RangeStats middle = tree.query(1, 3);
    require(middle.kills == 9 && middle.deaths == 6 && middle.assists == 7,
            "segment tree range sum failed");
    const RangeStats empty = tree.query(2, 2);
    require(empty.kills == 0 && empty.deaths == 0 && empty.assists == 0,
            "segment tree empty range should return the identity");
    bool rejectedInvalidRange = false;
    try {
        tree.query(3, 5);
    } catch (const std::out_of_range&) {
        rejectedInvalidRange = true;
    }
    require(rejectedInvalidRange, "segment tree should reject invalid ranges");
}

void testTrie()
{
    Trie names;
    names.insert("ahri", "Ahri");
    names.insert("ashe", "Ashe");
    names.insert("aatrox", "Aatrox");
    names.insert("zed", "Zed");
    const std::vector<std::string> suggestions = names.complete("a", 2);
    require(suggestions.size() == 2
                && suggestions[0] == "Aatrox"
                && suggestions[1] == "Ahri",
            "trie prefix suggestions or result limit failed");
    require(names.containsPrefix("ash") && !names.containsPrefix("x"),
            "trie prefix lookup failed");
    names.clear();
    require(names.size() == 0 && names.complete("a").empty(),
            "trie clear failed");
}
}

int main()
{
    try {
        testDynamicArray();
        testStack();
        testQueue();
        testPriorityQueue();
        testCircularQueue();
        testHashTable();
        testHashSet();
        testSparseMatrix();
        testSegmentTree();
        testTrie();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }

    std::cout << "All custom data structure tests passed.\n";
    return 0;
}
