public class LongOverflow {
    public static void main(String[] args) {
        long max = Long.MAX_VALUE, min = Long.MIN_VALUE;
        System.out.println(max + 1);
        System.out.println(min - 1);
        System.out.println(max * 3);
        System.out.println(min / -1);
        System.out.println(min % -1);
        System.out.println(-min);
        System.out.println(1L << 63);
        System.out.println(1L << 64);
        System.out.println(-1L >>> 1);
        System.out.println(-1L >> 63);
        System.out.println((int) 0x123456789AL);
        System.out.println((long) Integer.MIN_VALUE - 1);
        System.out.println(Integer.MAX_VALUE + 1L);
        System.out.println(Integer.MAX_VALUE * 2);
        System.out.println(Integer.MAX_VALUE * 2L);
        long fact = 1;
        for (int i = 1; i <= 25; i++) {
            fact *= i;
            System.out.println(i + "! = " + fact);
        }
        long a = 6364136223846793005L, c = 1442695040888963407L, s = 42;
        for (int i = 0; i < 10; i++) {
            s = s * a + c;
            System.out.println("lcg " + s + " " + (s >>> 33) + " " + (int) (s >>> 40));
        }
        long fib = 0, next = 1;
        for (int i = 0; i < 100; i++) {
            long t = fib + next;
            fib = next;
            next = t;
        }
        System.out.println("fib(100) mod 2^64 = " + fib);
        System.out.println(Long.MIN_VALUE == -Long.MIN_VALUE);
        System.out.println(Math.abs(Long.MIN_VALUE));
        System.out.println(Long.compare(min, max) + " " + Long.signum(-5L) + " " + Long.hashCode(min));
    }
}
