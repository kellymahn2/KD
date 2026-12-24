/**************************************************************************/
/*  safe_list.h                                                           */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include <atomic>
#include <functional>
#include <type_traits>

// Design goals for these classes:
// - Accessing this list with an iterator will never result in a use-after free,
//   even if the element being accessed has been logically removed from the list on
//   another thread.
// - Logical deletion from the list will not result in deallocation at that time,
//   instead the node will be deallocated at a later time when it is safe to do so.
// - No blocking synchronization primitives will be used.

// This is used in very specific areas of the engine where it's critical that these guarantees are held.
namespace Kaidel
{
	template <typename T>
	class SafeList {
		struct Node {
			std::atomic<Node*> Next = nullptr;

			// If the node is logically deleted, this pointer will typically point
			// to the previous list item in time that was also logically deleted.
			std::atomic<Node*> KillNext = nullptr;

			T Value;
		};

		std::atomic<Node*> Head = nullptr;
		std::atomic<Node*> KillList = nullptr;

		std::atomic_uint IteratorCount = 0;

	public:
		class Iterator {
			friend class SafeList;

			Node* Current = nullptr;
			SafeList* List = nullptr;

			Iterator() {}
			Iterator(Node* current, SafeList* list) :
				Current(current), List(list) {
				List->IteratorCount++;
			}

		public:
			~Iterator() {
				if (List)
				{
					List->IteratorCount--;
				}
			}

			Iterator(const Iterator& other)
			{
				other.List->IteratorCount++;
				List = other.List;
				Current = other.Current;
			}

			Iterator(Iterator&& other)
			{
				List = other.List;
				Current = other.Current;
				other.List = nullptr;
				other.Current = nullptr;
			}

			Iterator& operator=(const Iterator&) = delete;
		public:
			T& operator*() {
				return Current->Value;
			}

			Iterator& operator++() {
				Current = Current->Next;
				return *this;
			}

			// These two operators are mostly useful for comparisons to nullptr.
			bool operator==(const void* other) const {
				return Current == other;
			}

			bool operator!=(const void* other) const {
				return Current != other;
			}

			// These two allow easy range-based for loops.
			bool operator==(const Iterator& other) const {
				return Current == other.Current;
			}

			bool operator!=(const Iterator& other) const {
				return Current != other.Current;
			}
		};

	public:
		// Calling this will cause an allocation.
		void Insert(T&& value) {
			Node* newNode = new Node;
			newNode->Value = std::move(value);
			Node* expected = nullptr;
			do {
				expected = Head.load();
				newNode->Next.store(expected);
			} while (!Head.compare_exchange_strong(expected, newNode));
		}
		void Insert(const T& value) {
			Node* newNode = new Node;
			newNode->Value = value;
			Node* expected = nullptr;
			do {
				expected = Head.load();
				newNode->Next.store(expected);
			} while (!Head.compare_exchange_strong(expected, newNode));
		}

		Iterator Find(const T& value) {
			for (Iterator it = begin(); it != end(); ++it) {
				if (*it == value) {
					return it;
				}
			}
			return end();
		}

		void Erase(const T& value) {
			Iterator temp = Find(value);
			Erase(temp);
		}

		void Erase(Iterator it) {
			if (Find(it.Current->Value) == nullptr) {
				// Not in the list, nothing to do.
				return;
			}
			// First, remove the node from the list.
			while (true) {
				Iterator prev = begin();
				Node* expected = prev.Current;
				for (; prev != end(); ++prev) {
					if (prev.Current && prev.Current->Next == it.Current) {
						break;
					}
				}
				if (prev != end()) {
					// There exists a node before this.
					prev.Current->Next.store(it.Current->Next.load());
					// Done.
					break;
				}
				else {
					if (Head.compare_exchange_strong(/* expected= */ expected, /* new= */ it.Current->Next.load())) {
						// Successfully reassigned the head pointer before another thread changed it to something else.
						break;
					}
					// Fall through upon failure, try again.
				}
			}
			// Then queue it for deletion by putting it in the node graveyard.
			// Don't touch `next` because an iterator might still be pointing at this node.
			Node* expected = nullptr;
			do {
				expected = KillList.load();
				it.Current->KillNext.store(expected);
			} while (!KillList.compare_exchange_strong(/* expected= */ expected, /* new= */ it.Current));
		}

		Iterator begin() {
			Iterator it{ nullptr, this };
			it.Current = Head.load();
			return it;
		}

		Iterator end() {
			return Iterator();
		}

		// Calling this will cause zero to many deallocations.
		bool Cleanup() {
			Node* current = nullptr;
			Node* newKillHead = nullptr;
			do {
				// The access order here is theoretically important.
				current = KillList.load();
				if (IteratorCount.load() != 0) {
					// It's not safe to clean up with an active iterator, because that iterator
					// could be pointing to an element that we want to delete.
					return false;
				}
				// Any iterator created after this point will never point to a deleted node.
				// Swap it out with the current graveyard head.
			} while (!KillList.compare_exchange_strong(/* expected= */ current, /* new= */ newKillHead));
			// Our graveyard list is now unreachable by any active iterators,
			// detached from the main graveyard head and ready for deletion.
			while (current) {
				Node* temp = current;
				current = current->KillNext;
				delete temp;
			}
			return true;
		}

		~SafeList() {
			for (auto it = begin(); it != end(); ++it)
			{
				Erase(it);
			}

			Cleanup();
		}
	};
}

