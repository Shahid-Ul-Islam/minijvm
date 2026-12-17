package java.lang;

/** Boxed long plus the long utilities test programs use. */
public final class Long implements Comparable<Long> {
    public static final long MIN_VALUE = 0x8000000000000000L;
    public static final long MAX_VALUE = 0x7fffffffffffffffL;
    public static final int SIZE = 64;
    public static final int BYTES = 8;

    private static final Long[] CACHE = new Long[256];

    static {
        for (int i = 0; i < CACHE.length; i++) CACHE[i] = new Long(i - 128);
    }

    private final long value;

    @Deprecated
    public Long(long value) {
        this.value = value;
    }

    public static Long valueOf(long l) {
        if (l >= -128 && l <= 127) return CACHE[(int) l + 128];
        return new Long(l);
    }

    public static Long valueOf(String s) {
        return valueOf(parseLong(s, 10));
    }

    public long longValue() { return value; }
    public int intValue() { return (int) value; }

    public String toString() { return toString(value); }

    public int hashCode() { return hashCode(value); }

    public static int hashCode(long value) { return (int) (value ^ (value >>> 32)); }

    public boolean equals(Object obj) {
        return obj instanceof Long && value == ((Long) obj).value;
    }

    public int compareTo(Long other) { return compare(value, other.value); }

    public static int compare(long x, long y) { return (x < y) ? -1 : ((x == y) ? 0 : 1); }

    public static int compareUnsigned(long x, long y) { return compare(x + MIN_VALUE, y + MIN_VALUE); }

    public static int signum(long i) { return (int) ((i >> 63) | (-i >>> 63)); }

    public static long sum(long a, long b) { return a + b; }
    public static long max(long a, long b) { return Math.max(a, b); }
    public static long min(long a, long b) { return Math.min(a, b); }

    public static String toString(long i) {
        return toString(i, 10);
    }

    public static String toString(long i, int radix) {
        if (radix < 2 || radix > 36) radix = 10;
        if (i == 0) return "0";
        char[] buf = new char[65];
        int pos = 65;
        boolean negative = i < 0;
        if (!negative) i = -i;
        while (i != 0) {
            buf[--pos] = Character.forDigit((int) -(i % radix), radix);
            i = i / radix;
        }
        if (negative) buf[--pos] = '-';
        return new String(buf, pos, 65 - pos);
    }

    public static String toHexString(long i) { return toUnsignedString(i, 4); }
    public static String toOctalString(long i) { return toUnsignedString(i, 3); }
    public static String toBinaryString(long i) { return toUnsignedString(i, 1); }

    private static String toUnsignedString(long i, int shift) {
        char[] buf = new char[64];
        int pos = 64;
        long mask = (1L << shift) - 1;
        do {
            buf[--pos] = Character.forDigit((int) (i & mask), 16);
            i >>>= shift;
        } while (i != 0);
        return new String(buf, pos, 64 - pos);
    }

    public static String toUnsignedString(long i) {
        if (i >= 0) return toString(i);
        long quotient = (i >>> 1) / 5;
        long rem = i - quotient * 10;
        return toString(quotient) + rem;
    }

    public static long parseLong(String s) {
        return parseLong(s, 10);
    }

    public static long parseLong(String s, int radix) {
        if (s == null) System.raise("java/lang/NumberFormatException", "Cannot parse null string: null");
        int n = s.length();
        if (n == 0) badNumber(s);
        int i = 0;
        boolean negative = false;
        long limit = -MAX_VALUE;
        char first = s.charAt(0);
        if (first == '-' || first == '+') {
            negative = first == '-';
            if (negative) limit = MIN_VALUE;
            if (n == 1) badNumber(s);
            i = 1;
        }
        long multmin = limit / radix;
        long result = 0;
        while (i < n) {
            int digit = Character.digit(s.charAt(i++), radix);
            if (digit < 0 || result < multmin) badNumber(s);
            result *= radix;
            if (result < limit + digit) badNumber(s);
            result -= digit;
        }
        return negative ? result : -result;
    }

    private static void badNumber(String s) {
        System.raise("java/lang/NumberFormatException", "For input string: \"" + s + "\"");
    }

    public static int bitCount(long i) {
        i = i - ((i >>> 1) & 0x5555555555555555L);
        i = (i & 0x3333333333333333L) + ((i >>> 2) & 0x3333333333333333L);
        i = (i + (i >>> 4)) & 0x0f0f0f0f0f0f0f0fL;
        i = i + (i >>> 8);
        i = i + (i >>> 16);
        i = i + (i >>> 32);
        return (int) i & 0x7f;
    }

    public static int numberOfLeadingZeros(long i) {
        int x = (int) (i >>> 32);
        return x == 0 ? 32 + Integer.numberOfLeadingZeros((int) i) : Integer.numberOfLeadingZeros(x);
    }

    public static int numberOfTrailingZeros(long i) {
        int x = (int) i;
        return x == 0 ? 32 + Integer.numberOfTrailingZeros((int) (i >>> 32)) : Integer.numberOfTrailingZeros(x);
    }

    public static long highestOneBit(long i) { return i & (MIN_VALUE >>> numberOfLeadingZeros(i)); }
    public static long lowestOneBit(long i) { return i & -i; }

    public static long rotateLeft(long i, int distance) { return (i << distance) | (i >>> -distance); }
    public static long rotateRight(long i, int distance) { return (i >>> distance) | (i << -distance); }

    public static long reverse(long i) {
        long r = 0;
        for (int k = 0; k < 64; k++) {
            r = (r << 1) | (i & 1);
            i >>>= 1;
        }
        return r;
    }
}
