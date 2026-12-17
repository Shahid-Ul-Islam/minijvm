public class UncaughtNullPointer {
    static class Node {
        int value;
        Node next;
        Node(int v, Node n) { value = v; next = n; }
    }

    public static void main(String[] args) {
        Node list = new Node(1, new Node(2, new Node(3, null)));
        Node p = list;
        for (int i = 0; i < 5; i++) {
            System.out.println("value " + p.value);
            p = p.next;
        }
    }
}
