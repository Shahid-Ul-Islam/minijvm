public class Recursion {
    static long factorial(int n) { return n <= 1 ? 1 : n * factorial(n - 1); }
    static int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
    static int gcd(int a, int b) { return b == 0 ? a : gcd(b, a % b); }
    static int ackermann(int m, int n) {
        if (m == 0) return n + 1;
        if (n == 0) return ackermann(m - 1, 1);
        return ackermann(m - 1, ackermann(m, n - 1));
    }
    static boolean isEven(int n) { return n == 0 || isOdd(n - 1); }
    static boolean isOdd(int n) { return n != 0 && isEven(n - 1); }
    static int depth(int n) { return n == 0 ? 0 : 1 + depth(n - 1); }
    static long power(long base, int exp) {
        if (exp == 0) return 1;
        long half = power(base, exp / 2);
        return exp % 2 == 0 ? half * half : half * half * base;
    }
    static String binary(int n) { return n < 2 ? "" + n : binary(n / 2) + (n % 2); }
    static int sumDigits(long n) { return n == 0 ? 0 : (int) (n % 10) + sumDigits(n / 10); }

    public static void main(String[] args) {
        for (int i = 0; i <= 20; i++) System.out.println("fact " + i + " " + factorial(i));
        System.out.println("fib 27 " + fib(27));
        System.out.println("gcd " + gcd(1071, 462) + " " + gcd(17, 5) + " " + gcd(0, 9));
        System.out.println("ackermann(2,3) " + ackermann(2, 3) + " ackermann(3,3) " + ackermann(3, 3));
        System.out.println("even/odd " + isEven(100) + " " + isOdd(77) + " " + isEven(31));
        System.out.println("depth " + depth(5000));
        System.out.println("power " + power(3, 39) + " " + power(2, 62) + " " + power(7, 30));
        System.out.println("binary " + binary(1023) + " " + binary(37));
        System.out.println("digits " + sumDigits(9876543210123L));
    }
}
