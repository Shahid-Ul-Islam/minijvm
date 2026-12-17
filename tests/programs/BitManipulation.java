public class BitManipulation {
    static int popcount(long x) {
        int c = 0;
        while (x != 0) { x &= x - 1; c++; }
        return c;
    }

    static int reverseBits(int x) {
        int r = 0;
        for (int i = 0; i < 32; i++) { r = (r << 1) | (x & 1); x >>>= 1; }
        return r;
    }

    public static void main(String[] args) {
        int[] values = {0, 1, -1, 42, Integer.MIN_VALUE, Integer.MAX_VALUE, 0x55aa55aa, 1 << 20, -12345};
        for (int v : values) {
            System.out.println(v + ": bits=" + Integer.bitCount(v) + "/" + popcount(v & 0xffffffffL)
                    + " hex=" + Integer.toHexString(v) + " oct=" + Integer.toOctalString(v) + " bin=" + Integer.toBinaryString(v)
                    + " nlz=" + Integer.numberOfLeadingZeros(v) + " ntz=" + Integer.numberOfTrailingZeros(v)
                    + " hob=" + Integer.highestOneBit(v) + " lob=" + Integer.lowestOneBit(v)
                    + " rev=" + Integer.reverse(v) + "/" + reverseBits(v) + " rb=" + Integer.reverseBytes(v)
                    + " rol=" + Integer.rotateLeft(v, 7) + " ror=" + Integer.rotateRight(v, 7) + " sig=" + Integer.signum(v));
        }
        long[] longs = {0L, -1L, Long.MIN_VALUE, 0x0123456789abcdefL, 1L << 40};
        for (long v : longs) {
            System.out.println(v + ": bits=" + Long.bitCount(v) + "/" + popcount(v) + " hex=" + Long.toHexString(v)
                    + " bin.len=" + Long.toBinaryString(v).length() + " nlz=" + Long.numberOfLeadingZeros(v)
                    + " ntz=" + Long.numberOfTrailingZeros(v) + " rol=" + Long.rotateLeft(v, 13) + " rev=" + Long.reverse(v)
                    + " hob=" + Long.highestOneBit(v));
        }
        int set = 0;
        for (int i = 0; i < 32; i += 3) set |= 1 << i;
        StringBuilder members = new StringBuilder();
        for (int i = 0; i < 32; i++) if ((set & (1 << i)) != 0) members.append(i).append(',');
        System.out.println("set " + Integer.toHexString(set) + " members " + members);
        int gray = 0;
        StringBuilder grays = new StringBuilder();
        for (int i = 0; i < 16; i++) { gray = i ^ (i >> 1); grays.append(gray).append(' '); }
        System.out.println("gray " + grays);
        System.out.println(Integer.toUnsignedString(-1) + " " + Long.toUnsignedString(-1L) + " " + Integer.divideUnsigned(-1, 3)
                + " " + Integer.remainderUnsigned(-7, 10) + " " + Integer.compareUnsigned(-1, 1) + " " + Integer.toUnsignedLong(-2));
        System.out.println(Integer.toString(255, 16) + " " + Integer.toString(-255, 2) + " " + Long.toString(Long.MIN_VALUE, 36)
                + " " + Integer.toString(Integer.MIN_VALUE, 7));
    }
}
