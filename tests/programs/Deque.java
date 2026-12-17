public class Deque {
    static class Node {
        String value;
        Node prev, next;
        Node(String value) { this.value = value; }
    }

    Node head, tail;
    int size;

    void pushFront(String v) {
        Node n = new Node(v);
        n.next = head;
        if (head != null) head.prev = n; else tail = n;
        head = n;
        size++;
    }

    void pushBack(String v) {
        Node n = new Node(v);
        n.prev = tail;
        if (tail != null) tail.next = n; else head = n;
        tail = n;
        size++;
    }

    String popFront() {
        if (head == null) return null;
        String v = head.value;
        head = head.next;
        if (head != null) head.prev = null; else tail = null;
        size--;
        return v;
    }

    String popBack() {
        if (tail == null) return null;
        String v = tail.value;
        tail = tail.prev;
        if (tail != null) tail.next = null; else head = null;
        size--;
        return v;
    }

    String forward() {
        StringBuilder sb = new StringBuilder();
        for (Node n = head; n != null; n = n.next) sb.append(n.value).append(' ');
        return sb.toString();
    }

    String backward() {
        StringBuilder sb = new StringBuilder();
        for (Node n = tail; n != null; n = n.prev) sb.append(n.value).append(' ');
        return sb.toString();
    }

    public static void main(String[] args) {
        Deque d = new Deque();
        for (int i = 0; i < 6; i++) {
            if (i % 2 == 0) d.pushBack("b" + i); else d.pushFront("f" + i);
        }
        System.out.println(d.forward() + "| " + d.backward() + "| size " + d.size);
        System.out.println(d.popFront() + " " + d.popBack() + " " + d.size);
        System.out.println(d.forward());
        while (d.size > 0) System.out.print(d.popBack() + ",");
        System.out.println();
        System.out.println(d.popFront() + " " + d.popBack() + " " + (d.head == null) + " " + (d.tail == null));
        // palindrome check with a deque of characters
        String[] words = {"racecar", "level", "minijvm", "abba", "a", ""};
        for (String w : words) {
            Deque q = new Deque();
            for (int i = 0; i < w.length(); i++) q.pushBack(String.valueOf(w.charAt(i)));
            boolean pal = true;
            while (q.size > 1) if (!q.popFront().equals(q.popBack())) pal = false;
            System.out.println("'" + w + "' palindrome: " + pal);
        }
    }
}
