public class LinkedListOps {
    static class Node {
        int value;
        Node next;
        Node(int value, Node next) { this.value = value; this.next = next; }
    }

    static class IntList {
        Node head;
        int size;

        void addFirst(int v) { head = new Node(v, head); size++; }

        void addLast(int v) {
            Node n = new Node(v, null);
            if (head == null) head = n;
            else {
                Node p = head;
                while (p.next != null) p = p.next;
                p.next = n;
            }
            size++;
        }

        void insertSorted(int v) {
            if (head == null || head.value >= v) { addFirst(v); return; }
            Node p = head;
            while (p.next != null && p.next.value < v) p = p.next;
            p.next = new Node(v, p.next);
            size++;
        }

        boolean remove(int v) {
            if (head == null) return false;
            if (head.value == v) { head = head.next; size--; return true; }
            for (Node p = head; p.next != null; p = p.next) {
                if (p.next.value == v) { p.next = p.next.next; size--; return true; }
            }
            return false;
        }

        void reverse() {
            Node prev = null, cur = head;
            while (cur != null) {
                Node next = cur.next;
                cur.next = prev;
                prev = cur;
                cur = next;
            }
            head = prev;
        }

        Node middle() {
            Node slow = head, fast = head;
            while (fast != null && fast.next != null) { slow = slow.next; fast = fast.next.next; }
            return slow;
        }

        public String toString() {
            StringBuilder sb = new StringBuilder("[");
            for (Node p = head; p != null; p = p.next) {
                sb.append(p.value);
                if (p.next != null) sb.append(", ");
            }
            return sb.append("] size=").append(size).toString();
        }
    }

    static Node mergeSorted(Node a, Node b) {
        Node dummy = new Node(0, null), tail = dummy;
        while (a != null && b != null) {
            if (a.value <= b.value) { tail.next = a; a = a.next; } else { tail.next = b; b = b.next; }
            tail = tail.next;
        }
        tail.next = a != null ? a : b;
        return dummy.next;
    }

    public static void main(String[] args) {
        IntList list = new IntList();
        for (int i = 0; i < 10; i++) list.addLast(i * i % 7);
        System.out.println(list);
        list.reverse();
        System.out.println(list);
        System.out.println("middle " + list.middle().value);
        System.out.println("remove 4: " + list.remove(4) + ", remove 99: " + list.remove(99));
        System.out.println(list);

        IntList sorted = new IntList();
        int[] values = {50, 10, 40, 20, 30, 10, 60, -5};
        for (int v : values) sorted.insertSorted(v);
        System.out.println(sorted);

        IntList other = new IntList();
        for (int v = 5; v < 70; v += 15) other.addLast(v);
        IntList merged = new IntList();
        merged.head = mergeSorted(sorted.head, other.head);
        merged.size = sorted.size + other.size;
        System.out.println(merged);

        IntList big = new IntList();
        for (int i = 0; i < 2000; i++) big.addFirst(i);
        long sum = 0;
        for (Node p = big.head; p != null; p = p.next) sum += p.value;
        System.out.println("big size " + big.size + " sum " + sum);
    }
}
