package java.lang;

/** Boxed int plus the int utilities test programs use. */
public final class Integer implements Comparable<Integer> {
    public static final int MIN_VALUE = 0x80000000;
    public static final int MAX_VALUE = 0x7fffffff;
    public static final int SIZE = 32;
    public static final int BYTES = 4;

    private static final char[] DIGITS = {
        '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h',
        'i', 'j', 'k', 'l', 'm', 'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z'
    };

    // Values -128..127 are boxed to shared instances, as the JLS requires.
    private static final Integer[] CACHE = new Integer[256];

    static {
        for (int i = 0; i < CACHE.length; i++) CACHE[i] = new Integer(i - 128);
    }

    private final int value;

    @Deprecated
    public Integer(int value) {
        this.value = value;
    }

    public static Integer valueOf(int i) {
        if (i >= -128 && i <= 127) return CACHE[i + 128];
        return new Integer(i);
    }

    public static Integer valueOf(String s) {
        return valueOf(parseInt(s, 10));
    }

    public int intValue() { return value; }
    public long longValue() { return value; }
    public short shortValue() { return (short) value; }
    public byte byteValue() { return (byte) value; }

    public String toString() { return toString(value); }

    public int hashCode() { return value; }

    public static int hashCode(int value) { return value; }

    public boolean equals(Object obj) {
        return obj instanceof Integer && value == ((Integer) obj).value;
    }

    public int compareTo(Integer other) { return compare(value, other.value); }

    public static int compare(int x, int y) { return (x < y) ? -1 : ((x == y) ? 0 : 1); }

    public static int compareUnsigned(int x, int y) { return compare(x + MIN_VALUE, y + MIN_VALUE); }

    public static int signum(int i) { return (i >> 31) | (-i >>> 31); }

    public static int sum(int a, int b) { return a + b; }
    public static int max(int a, int b) { return Math.max(a, b); }
    public static int min(int a, int b) { return Math.min(a, b); }

    public static String toString(int i) {
        return toString(i, 10);
    }

    public static String toString(int i, int radix) {
        if (radix < 2 || radix > 36) radix = 10;
        if (i == 0) return "0";
        char[] buf = new char[33];
        int pos = 33;
        boolean negative = i < 0;
        // Work with negative values so MIN_VALUE needs no special case.
        if (!negative) i = -i;
        while (i != 0) {
            buf[--pos] = DIGITS[-(i % radix)];
            i = i / radix;
        }
        if (negative) buf[--pos] = '-';
        return new String(buf, pos, 33 - pos);
    }

    public static String toHexString(int i) { return toUnsignedString(i, 4); }
    public static String toOctalString(int i) { return toUnsignedString(i, 3); }
    public static String toBinaryString(int i) { return toUnsignedString(i, 1); }

    private static String toUnsignedString(int i, int shift) {
        char[] buf = new char[32];
        int pos = 32;
        int mask = (1 << shift) - 1;
        do {
            buf[--pos] = DIGITS[i & mask];
            i >>>= shift;
        } while (i != 0);
        return new String(buf, pos, 32 - pos);
    }

    public static int parseInt(String s) {
        return parseInt(s, 10);
    }

    public static int parseInt(String s, int radix) {
        if (s == null) System.raise("java/lang/NumberFormatException", "Cannot parse null string: null");
        int n = s.length();
        if (n == 0) badNumber(s, radix);
        int i = 0;
        boolean negative = false;
        int limit = -MAX_VALUE;
        char first = s.charAt(0);
        if (first == '-' || first == '+') {
            negative = first == '-';
            if (negative) limit = MIN_VALUE;
            if (n == 1) badNumber(s, radix);
            i = 1;
        }
        int multmin = limit / radix;
        int result = 0;
        while (i < n) {
            int digit = Character.digit(s.charAt(i++), radix);
            if (digit < 0 || result < multmin) badNumber(s, radix);
            result *= radix;
            if (result < limit + digit) badNumber(s, radix);
            result -= digit;
        }
        return negative ? result : -result;
    }

    private static void badNumber(String s, int radix) {
        System.raise("java/lang/NumberFormatException",
                "For input string: \"" + s + "\"" + (radix == 10 ? "" : " under radix " + radix));
    }

    public static int bitCount(int i) {
        i = i - ((i >>> 1) & 0x55555555);
        i = (i & 0x33333333) + ((i >>> 2) & 0x33333333);
        i = (i + (i >>> 4)) & 0x0f0f0f0f;
        i = i + (i >>> 8);
        i = i + (i >>> 16);
        return i & 0x3f;
    }

    public static int highestOneBit(int i) { return i & (MIN_VALUE >>> numberOfLeadingZeros(i)); }
    public static int lowestOneBit(int i) { return i & -i; }

    public static int numberOfLeadingZeros(int i) {
        if (i <= 0) return i == 0 ? 32 : 0;
        int n = 31;
        if (i >= 1 << 16) { n -= 16; i >>>= 16; }
        if (i >= 1 << 8) { n -= 8; i >>>= 8; }
        if (i >= 1 << 4) { n -= 4; i >>>= 4; }
        if (i >= 1 << 2) { n -= 2; i >>>= 2; }
        return n - (i >>> 1);
    }

    public static int numberOfTrailingZeros(int i) {
        if (i == 0) return 32;
        int n = 0;
        while ((i & 1) == 0) {
            i >>>= 1;
            n++;
        }
        return n;
    }

    public static int reverse(int i) {
        int r = 0;
        for (int k = 0; k < 32; k++) {
            r = (r << 1) | (i & 1);
            i >>>= 1;
        }
        return r;
    }

    public static int reverseBytes(int i) {
        return (i << 24) | ((i & 0xff00) << 8) | ((i >>> 8) & 0xff00) | (i >>> 24);
    }

    public static int rotateLeft(int i, int distance) { return (i << distance) | (i >>> -distance); }
    public static int rotateRight(int i, int distance) { return (i >>> distance) | (i << -distance); }

    public static int divideUnsigned(int dividend, int divisor) {
        return (int) (toUnsignedLong(dividend) / toUnsignedLong(divisor));
    }

    public static int remainderUnsigned(int dividend, int divisor) {
        return (int) (toUnsignedLong(dividend) % toUnsignedLong(divisor));
    }

    public static long toUnsignedLong(int x) { return ((long) x) & 0xffffffffL; }

    public static String toUnsignedString(int i) { return Long.toString(toUnsignedLong(i)); }
}
