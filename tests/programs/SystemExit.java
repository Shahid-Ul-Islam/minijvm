public class SystemExit {
    static int depth(int n) {
        if (n == 3) {
            System.out.println("exiting from depth " + n);
            System.exit(42);
        }
        return depth(n + 1) + 1;
    }

    public static void main(String[] args) {
        System.out.println("start");
        System.out.println(depth(0));
        System.out.println("not reached");
    }
}
