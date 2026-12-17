public class BinarySearchTree {
    static class Node {
        int key;
        String value;
        Node left, right;
        Node(int key, String value) { this.key = key; this.value = value; }
    }

    Node root;
    int size;

    void put(int key, String value) { root = put(root, key, value); }

    Node put(Node n, int key, String value) {
        if (n == null) { size++; return new Node(key, value); }
        if (key < n.key) n.left = put(n.left, key, value);
        else if (key > n.key) n.right = put(n.right, key, value);
        else n.value = value;
        return n;
    }

    String get(int key) {
        Node n = root;
        while (n != null) {
            if (key == n.key) return n.value;
            n = key < n.key ? n.left : n.right;
        }
        return null;
    }

    void delete(int key) { root = delete(root, key); }

    Node delete(Node n, int key) {
        if (n == null) return null;
        if (key < n.key) n.left = delete(n.left, key);
        else if (key > n.key) n.right = delete(n.right, key);
        else {
            size--;
            if (n.left == null) return n.right;
            if (n.right == null) return n.left;
            Node m = n.right;
            while (m.left != null) m = m.left;
            n.key = m.key;
            n.value = m.value;
            size++;
            n.right = delete(n.right, m.key);
        }
        return n;
    }

    int height(Node n) { return n == null ? 0 : 1 + Math.max(height(n.left), height(n.right)); }

    void inorder(Node n, StringBuilder sb) {
        if (n == null) return;
        inorder(n.left, sb);
        sb.append(n.key).append('=').append(n.value).append(' ');
        inorder(n.right, sb);
    }

    void preorder(Node n, StringBuilder sb) {
        if (n == null) return;
        sb.append(n.key).append(' ');
        preorder(n.left, sb);
        preorder(n.right, sb);
    }

    String dump() {
        StringBuilder sb = new StringBuilder();
        inorder(root, sb);
        sb.append("| pre: ");
        preorder(root, sb);
        return sb.append("| size ").append(size).append(" height ").append(height(root)).toString();
    }

    public static void main(String[] args) {
        BinarySearchTree t = new BinarySearchTree();
        int[] keys = {50, 30, 70, 20, 40, 60, 80, 35, 45, 65};
        for (int k : keys) t.put(k, "v" + k);
        System.out.println(t.dump());
        t.put(40, "forty");
        System.out.println(t.get(40) + " " + t.get(65) + " " + t.get(99));
        t.delete(20);
        t.delete(30);
        t.delete(50);
        t.delete(12345);
        System.out.println(t.dump());
        BinarySearchTree big = new BinarySearchTree();
        int x = 1;
        for (int i = 0; i < 1000; i++) {
            x = (x * 7919 + 13) % 10007;
            big.put(x, null);
        }
        System.out.println("big size " + big.size + " height " + big.height(big.root));
    }
}
