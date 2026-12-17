public class UncaughtDivideByZero {
    static int ratio(int a, int b) { return a / b; }

    public static void main(String[] args) {
        int total = 0;
        for (int i = 5; i >= 0; i--) {
            total += ratio(100, i);
            System.out.println("i=" + i + " total=" + total);
        }
        System.out.println("never printed");
    }
}
