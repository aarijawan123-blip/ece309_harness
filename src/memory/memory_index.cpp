#include "memory/memory_index.h"

#include <algorithm>
#include <utility>

MemoryIndex::~MemoryIndex() {
    clear();
}

bool MemoryIndex::insert(MemoryRecord rec) {
    // link points to the root pointer or a parent's child pointer.
    Node** link = &root_;
    while (*link) {
        if (rec.id == (*link)->rec.id) return false;
        link = rec.id < (*link)->rec.id ? &(*link)->left : &(*link)->right;
    }
    *link = new Node{std::move(rec), nullptr, nullptr};
    ++count_;
    return true;
}

const MemoryRecord* MemoryIndex::find(std::uint64_t id) const {
    const Node* node = root_;
    while (node) {
        if (id == node->rec.id) return &node->rec;
        node = id < node->rec.id ? node->left : node->right;
    }
    return nullptr;
}

bool MemoryIndex::remove(std::uint64_t id) {
    Node** link = &root_;
    while (*link && (*link)->rec.id != id)
        link = id < (*link)->rec.id ? &(*link)->left : &(*link)->right;
    if (!*link) return false;

    Node* node = *link;
    if (node->left && node->right) {
        // Replace the record with its successor, then splice out that node.
        Node** successor = &node->right;
        while ((*successor)->left) successor = &(*successor)->left;
        Node* victim = *successor;
        node->rec = std::move(victim->rec);
        *successor = victim->right;
        delete victim;
    } else {
        *link = node->left ? node->left : node->right;
        delete node;
    }
    --count_;
    return true;
}

std::size_t MemoryIndex::size() const noexcept { return count_; }

std::size_t MemoryIndex::height_of(const Node* node) {
    if (!node) return 0;
    return 1 + std::max(height_of(node->left), height_of(node->right));
}

std::size_t MemoryIndex::height() const {
    return height_of(root_);
}

void MemoryIndex::in_order(
    const Node* node, const std::function<void(const MemoryRecord&)>& fn) {
    if (!node) return;
    in_order(node->left, fn);
    fn(node->rec);
    in_order(node->right, fn);
}

void MemoryIndex::for_each_in_order(
    const std::function<void(const MemoryRecord&)>& fn) const {
    in_order(root_, fn);
}

void MemoryIndex::destroy(Node* node) {
    if (!node) return;
    destroy(node->left);
    destroy(node->right);
    delete node;
}

void MemoryIndex::clear() {
    destroy(root_);
    root_ = nullptr;
    count_ = 0;
}
