public class IntArithmetic {
    static int sink;

    static void show(String label, int v) {
        System.out.println(label + " = " + v);
    }

    public static void main(String[] args) {
        int max = Integer.MAX_VALUE, min = Integer.MIN_VALUE;
        show("max + 1", max + 1);
        show("min - 1", min - 1);
        show("max * 2", max * 2);
        show("min * -1", min * -1);
        show("min / -1", min / -1);
        show("min % -1", min % -1);
        show("-min", -min);
        show("7 / 2", 7 / 2);
        show("-7 / 2", -7 / 2);
        show("7 % -3", 7 % -3);
        show("-7 % 3", -7 % 3);
        show("1 << 31", 1 << 31);
        show("1 << 32", 1 << 32);
        show("1 << -1", 1 << -1);
        show("-1 >> 5", -1 >> 5);
        show("-1 >>> 5", -1 >>> 5);
        show("-17 >> 2", -17 >> 2);
        show("-17 >>> 28", -17 >>> 28);
        show("0x0f0f & 0x00ff", 0x0f0f & 0x00ff);
        show("0x0f0f | 0x00ff", 0x0f0f | 0x00ff);
        show("0x0f0f ^ 0x00ff", 0x0f0f ^ 0x00ff);
        show("~12345", ~12345);
        int x = 10;
        x += 5; x -= 3; x *= 7; x /= 4; x %= 6; x <<= 3; x >>= 1; x >>>= 1; x &= 0xff; x |= 0x100; x ^= 0x55;
        show("compound", x);
        int i = 5;
        int a = i++ + ++i;
        int b = i-- - --i;
        show("a", a);
        show("b", b);
        show("i", i);
        int h = 0;
        for (int k = 0; k < 1000; k++) h = 31 * h + k * k;
        show("hash", h);
        long checksum = 0;
        for (int p = -50; p <= 50; p += 7)
            for (int q = -40; q <= 40; q += 9)
                if (q != 0) checksum = checksum * 31 + (p / q) + (p % q) * 1000;
        System.out.println("checksum " + checksum);
    }
}
