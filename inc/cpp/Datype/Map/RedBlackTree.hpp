// ASCII CPP-ISO11 TAB4 LF
// Docutitle: Red-Black Tree Map
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0

#ifndef UNISYM_DATYPE_MAP_REDBLACKTREE_HPP
#define UNISYM_DATYPE_MAP_REDBLACKTREE_HPP

#include "../../unisym"

namespace uni {

	template<typename Key>
	struct RedBlackTreeLess {
		bool operator()(const Key& left, const Key& right) const {
			return left < right;
		}
	};

	enum class RedBlackTreeInsertResult : byte {
		Inserted,
		Existing,
		OutOfMemory
	};

	template<typename Key, typename Value,
		typename Compare = RedBlackTreeLess<Key>>
	class RedBlackTree {
	public:
		struct Entry {
			const Key key;
			Value value;

			Entry(const Key& source_key, const Value& source_value)
				: key(source_key), value(source_value) {
			}
		};

		RedBlackTree(const Compare& comparison = Compare())
			: root(nullptr), count(0), compare(comparison) {
		}

		~RedBlackTree() {
			Clear();
		}

		RedBlackTree(const RedBlackTree&) = delete;
		RedBlackTree& operator=(const RedBlackTree&) = delete;

		RedBlackTree(RedBlackTree&& other) noexcept
			: root(other.root), count(other.count), compare(other.compare) {
			other.root = nullptr;
			other.count = 0;
		}

		RedBlackTree& operator=(RedBlackTree&& other) noexcept {
			if (this == &other) return *this;
			Clear();
			root = other.root;
			count = other.count;
			compare = other.compare;
			other.root = nullptr;
			other.count = 0;
			return *this;
		}

		RedBlackTreeInsertResult Insert(
			const Key& key, const Value& value) {
			Node* parent = nullptr;
			Node* current = root;
			while (current) {
				parent = current;
				if (compare(key, current->key))
					current = current->left;
				else if (compare(current->key, key))
					current = current->right;
				else
					return RedBlackTreeInsertResult::Existing;
			}

			Node* node = new (std::nothrow_t{}) Node(key, value);
			if (!node) return RedBlackTreeInsertResult::OutOfMemory;
			node->parent = parent;
			if (!parent)
				root = node;
			else if (compare(key, parent->key))
				parent->left = node;
			else
				parent->right = node;
			++count;
			InsertFixup(node);
			return RedBlackTreeInsertResult::Inserted;
		}

		bool Set(const Key& key, const Value& value) {
			Node* node = FindNode(key);
			if (node) {
				node->value = value;
				return true;
			}
			return Insert(key, value) == RedBlackTreeInsertResult::Inserted;
		}

		Value* Find(const Key& key) {
			Node* node = FindNode(key);
			return node ? &node->value : nullptr;
		}

		const Value* Find(const Key& key) const {
			const Node* node = FindNode(key);
			return node ? &node->value : nullptr;
		}

		Entry* Floor(const Key& key) {
			return const_cast<Entry*>(
				static_cast<const RedBlackTree*>(this)->Floor(key));
		}

		const Entry* Floor(const Key& key) const {
			const Node* current = root;
			const Node* candidate = nullptr;
			while (current) {
				if (compare(key, current->key)) {
					current = current->left;
				}
				else {
					candidate = current;
					if (!compare(current->key, key)) break;
					current = current->right;
				}
			}
			return candidate;
		}

		Entry* Ceiling(const Key& key) {
			return LowerBound(key);
		}

		const Entry* Ceiling(const Key& key) const {
			return LowerBound(key);
		}

		Entry* LowerBound(const Key& key) {
			return const_cast<Entry*>(
				static_cast<const RedBlackTree*>(this)->LowerBound(key));
		}

		const Entry* LowerBound(const Key& key) const {
			const Node* current = root;
			const Node* candidate = nullptr;
			while (current) {
				if (!compare(current->key, key)) {
					candidate = current;
					current = current->left;
				}
				else {
					current = current->right;
				}
			}
			return candidate;
		}

		Entry* UpperBound(const Key& key) {
			return const_cast<Entry*>(
				static_cast<const RedBlackTree*>(this)->UpperBound(key));
		}

		const Entry* UpperBound(const Key& key) const {
			const Node* current = root;
			const Node* candidate = nullptr;
			while (current) {
				if (compare(key, current->key)) {
					candidate = current;
					current = current->left;
				}
				else {
					current = current->right;
				}
			}
			return candidate;
		}

		bool Contains(const Key& key) const {
			return FindNode(key) != nullptr;
		}

		bool Remove(const Key& key) {
			Node* target = FindNode(key);
			if (!target) return false;

			Node* removed = target;
			Node* replacement = nullptr;
			Node* replacement_parent = nullptr;
			Color removed_color = removed->color;

			if (!target->left) {
				replacement = target->right;
				replacement_parent = target->parent;
				Transplant(target, target->right);
			}
			else if (!target->right) {
				replacement = target->left;
				replacement_parent = target->parent;
				Transplant(target, target->left);
			}
			else {
				removed = Minimum(target->right);
				removed_color = removed->color;
				replacement = removed->right;
				if (removed->parent == target) {
					replacement_parent = removed;
					if (replacement) replacement->parent = removed;
				}
				else {
					replacement_parent = removed->parent;
					Transplant(removed, removed->right);
					removed->right = target->right;
					removed->right->parent = removed;
				}
				Transplant(target, removed);
				removed->left = target->left;
				removed->left->parent = removed;
				removed->color = target->color;
			}

			delete target;
			--count;
			if (removed_color == Color::Black)
				RemoveFixup(replacement,
					replacement ? replacement->parent : replacement_parent);
			return true;
		}

		void Clear() {
			Destroy(root);
			root = nullptr;
			count = 0;
		}

		Entry* First() {
			return Minimum(root);
		}

		const Entry* First() const {
			return Minimum(root);
		}

		Entry* Last() {
			return Maximum(root);
		}

		const Entry* Last() const {
			return Maximum(root);
		}

		Entry* Next(const Entry& entry) {
			return const_cast<Entry*>(
				static_cast<const RedBlackTree*>(this)->Next(entry));
		}

		const Entry* Next(const Entry& entry) const {
			const Node* node = static_cast<const Node*>(&entry);
			if (node->right) return Minimum(node->right);
			const Node* parent = node->parent;
			while (parent && node == parent->right) {
				node = parent;
				parent = parent->parent;
			}
			return parent;
		}

		Entry* Previous(const Entry& entry) {
			return const_cast<Entry*>(
				static_cast<const RedBlackTree*>(this)->Previous(entry));
		}

		const Entry* Previous(const Entry& entry) const {
			const Node* node = static_cast<const Node*>(&entry);
			if (node->left) return Maximum(node->left);
			const Node* parent = node->parent;
			while (parent && node == parent->left) {
				node = parent;
				parent = parent->parent;
			}
			return parent;
		}

		stduint Count() const {
			return count;
		}

		bool isEmpty() const {
			return count == 0;
		}

	private:
		enum class Color : byte {
			Red,
			Black
		};

		struct Node : Entry {
			Node* parent;
			Node* left;
			Node* right;
			Color color;

			Node(const Key& key, const Value& value)
				: Entry(key, value), parent(nullptr), left(nullptr),
				right(nullptr), color(Color::Red) {
			}
		};

		Node* root;
		stduint count;
		Compare compare;

		static bool IsRed(const Node* node) {
			return node && node->color == Color::Red;
		}

		static bool IsBlack(const Node* node) {
			return !node || node->color == Color::Black;
		}

		Node* FindNode(const Key& key) {
			return const_cast<Node*>(
				static_cast<const RedBlackTree*>(this)->FindNode(key));
		}

		const Node* FindNode(const Key& key) const {
			const Node* current = root;
			while (current) {
				if (compare(key, current->key))
					current = current->left;
				else if (compare(current->key, key))
					current = current->right;
				else
					return current;
			}
			return nullptr;
		}

		static Node* Minimum(Node* node) {
			if (!node) return nullptr;
			while (node->left) node = node->left;
			return node;
		}

		static const Node* Minimum(const Node* node) {
			if (!node) return nullptr;
			while (node->left) node = node->left;
			return node;
		}

		static Node* Maximum(Node* node) {
			if (!node) return nullptr;
			while (node->right) node = node->right;
			return node;
		}

		static const Node* Maximum(const Node* node) {
			if (!node) return nullptr;
			while (node->right) node = node->right;
			return node;
		}

		void RotateLeft(Node* node) {
			Node* replacement = node->right;
			node->right = replacement->left;
			if (replacement->left)
				replacement->left->parent = node;
			replacement->parent = node->parent;
			if (!node->parent)
				root = replacement;
			else if (node == node->parent->left)
				node->parent->left = replacement;
			else
				node->parent->right = replacement;
			replacement->left = node;
			node->parent = replacement;
		}

		void RotateRight(Node* node) {
			Node* replacement = node->left;
			node->left = replacement->right;
			if (replacement->right)
				replacement->right->parent = node;
			replacement->parent = node->parent;
			if (!node->parent)
				root = replacement;
			else if (node == node->parent->right)
				node->parent->right = replacement;
			else
				node->parent->left = replacement;
			replacement->right = node;
			node->parent = replacement;
		}

		void InsertFixup(Node* node) {
			while (IsRed(node->parent)) {
				Node* parent = node->parent;
				Node* grandparent = parent->parent;
				if (parent == grandparent->left) {
					Node* uncle = grandparent->right;
					if (IsRed(uncle)) {
						parent->color = Color::Black;
						uncle->color = Color::Black;
						grandparent->color = Color::Red;
						node = grandparent;
					}
					else {
						if (node == parent->right) {
							node = parent;
							RotateLeft(node);
							parent = node->parent;
							grandparent = parent->parent;
						}
						parent->color = Color::Black;
						grandparent->color = Color::Red;
						RotateRight(grandparent);
					}
				}
				else {
					Node* uncle = grandparent->left;
					if (IsRed(uncle)) {
						parent->color = Color::Black;
						uncle->color = Color::Black;
						grandparent->color = Color::Red;
						node = grandparent;
					}
					else {
						if (node == parent->left) {
							node = parent;
							RotateRight(node);
							parent = node->parent;
							grandparent = parent->parent;
						}
						parent->color = Color::Black;
						grandparent->color = Color::Red;
						RotateLeft(grandparent);
					}
				}
			}
			root->color = Color::Black;
		}

		void Transplant(Node* target, Node* replacement) {
			if (!target->parent)
				root = replacement;
			else if (target == target->parent->left)
				target->parent->left = replacement;
			else
				target->parent->right = replacement;
			if (replacement) replacement->parent = target->parent;
		}

		void RemoveFixup(Node* node, Node* parent) {
			while (node != root && IsBlack(node)) {
				if (node == parent->left) {
					Node* sibling = parent->right;
					if (IsRed(sibling)) {
						sibling->color = Color::Black;
						parent->color = Color::Red;
						RotateLeft(parent);
						sibling = parent->right;
					}
					if (IsBlack(sibling ? sibling->left : nullptr) &&
						IsBlack(sibling ? sibling->right : nullptr)) {
						if (sibling) sibling->color = Color::Red;
						node = parent;
						parent = node->parent;
					}
					else {
						if (IsBlack(sibling ? sibling->right : nullptr)) {
							if (sibling && sibling->left)
								sibling->left->color = Color::Black;
							if (sibling) {
								sibling->color = Color::Red;
								RotateRight(sibling);
							}
							sibling = parent->right;
						}
						if (sibling) sibling->color = parent->color;
						parent->color = Color::Black;
						if (sibling && sibling->right)
							sibling->right->color = Color::Black;
						RotateLeft(parent);
						node = root;
						parent = nullptr;
					}
				}
				else {
					Node* sibling = parent->left;
					if (IsRed(sibling)) {
						sibling->color = Color::Black;
						parent->color = Color::Red;
						RotateRight(parent);
						sibling = parent->left;
					}
					if (IsBlack(sibling ? sibling->right : nullptr) &&
						IsBlack(sibling ? sibling->left : nullptr)) {
						if (sibling) sibling->color = Color::Red;
						node = parent;
						parent = node->parent;
					}
					else {
						if (IsBlack(sibling ? sibling->left : nullptr)) {
							if (sibling && sibling->right)
								sibling->right->color = Color::Black;
							if (sibling) {
								sibling->color = Color::Red;
								RotateLeft(sibling);
							}
							sibling = parent->left;
						}
						if (sibling) sibling->color = parent->color;
						parent->color = Color::Black;
						if (sibling && sibling->left)
							sibling->left->color = Color::Black;
						RotateRight(parent);
						node = root;
						parent = nullptr;
					}
				}
			}
			if (node) node->color = Color::Black;
		}

		static void Destroy(Node* node) {
			if (!node) return;
			Destroy(node->left);
			Destroy(node->right);
			delete node;
		}
	};

}

#endif
