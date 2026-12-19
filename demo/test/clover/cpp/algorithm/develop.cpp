int add(int, int);

int add(int a, int b) {
	a += b * 2;
	return a;
}

namespace dev {
	struct Point;
	struct Point {
		int x, y;
	};
	class Box {
		int hidden;
	protected:
		int guarded;
	public:
		int width, height;
	};
	union Number {
		int value, other;
	};
	struct Empty {};
	struct Frame {
		Empty tag;
		Point point;
		int total;
	};
	struct Node {
		int value;
		Node* next;
	};
	struct Samples {
		int values[3];
	};
	Point origin;
	Number number;
	Box box;
	Frame frame;
	Node global_node;
	Node* global_node_ptr = &global_node;
	int global_values[3];
	Samples global_samples;
	Node* global_nodes[2];
	int devi;
	Node* Identity(Node* node) {
		return node;
	}
	void ClearPointer(void** pointer) {
		*pointer = 0;
		return;
	}
	int devf() {
		int tmp = 0;
		devi = 0;
		return tmp;
	}
}

namespace other {
	struct Point {
		int value;
	};
}

namespace dev {
	namespace detail {
		int CheckRecords() {
			Point point, second;
			class Box local_box;
			union Number local_number;
			Frame local_frame;
			other::Point distinct;
			if (origin.x != 0) return 101;
			if (origin.y != 0) return 102;
			if (number.value != 0) return 103;
			if (box.width != 0) return 104;
			if (frame.point.y != 0) return 105;
			point.x = 3;
			(point).y = 4;
			second.x = point.x + point.y;
			local_box.width = second.x;
			local_box.height = 2;
			local_number.other = local_box.width * local_box.height;
			local_frame.point.x = local_number.other;
			local_frame.point.y = 2;
			local_frame.total = local_frame.point.x + local_frame.point.y;
			origin.x = local_frame.total;
			origin.y += point.y;
			distinct.value = ::dev::origin.x + origin.y;
			if (distinct.value != 20) return 106;
			if (point.x != 3) return 107;
			return 0;
		}
		int CheckPointers() {
			Node first, second;
			Node* current = &first;
			Node** reference = &current;
			const Node* readonly = &second;
			void* opaque = 0;
			first.value = 6;
			second.value = 8;
			current = &second;
			if ((*reference)->value != 8) return 201;
			if (Identity(current)->value != 8) return 202;
			current->next = &first;
			if (current->next->value != 6) return 203;
			if ((*current).value != 8) return 204;
			if (readonly->value != 8) return 205;
			if (global_node_ptr->value != 0) return 206;
			ClearPointer(&opaque);
			if (opaque != 0) return 207;
			return 0;
		}
		int CheckArrays() {
			int values[4], other_values[2];
			int matrix[2][3];
			Node first, second;
			Node* nodes[2];
			values[0] = 5;
			values[3] = values[0] + 2;
			other_values[1] = values[0] + 1;
			matrix[1][2] = values[3] + 1;
			global_values[2] = matrix[1][2];
			global_samples.values[1] = global_values[2] + 1;
			first.value = 10;
			second.value = 20;
			nodes[0] = &first;
			nodes[1] = &second;
			global_nodes[1] = nodes[1];
			if (values[3] != 7) return 301;
			if (other_values[1] != 6) return 302;
			if (matrix[1][2] != 8) return 303;
			if (global_values[0] != 0) return 304;
			if (global_samples.values[0] != 0) return 305;
			if (global_nodes[0] != 0) return 306;
			if (global_samples.values[1] != 9) return 307;
			if (nodes[0]->value + global_nodes[1]->value != 30) return 308;
			return 0;
		}
	}
}

// class devc {
// public:
// 	static int devci;
// }

int main() {
	int record_status = dev::detail::CheckRecords();
	if (record_status != 0) return record_status;
	int pointer_status = dev::detail::CheckPointers();
	if (pointer_status != 0) return pointer_status;
	int array_status = dev::detail::CheckArrays();
	if (array_status != 0) return array_status;
	int value = add(1, 3), offset = 2;
	value += offset;
	{
		int value = 4;
		value *= 2;
	}
	1 + 2;
	if (value > 8) {
		int matched = value == 9;
		if (value);
		if (matched != 0)
			if (value < 9)
				value = 0;
			else
				value = value <= 9;
	}
	else if (value >= 9)
		value = 0;
	else
		value = 0;
	value += 8;
	return value;
}
