public class PrimitiveDefaults {
    static boolean sz;
    static byte sb;
    static char sc;
    static short ss;
    static int si;
    static long sl;
    static String sstr;
    static int[] sarr;

    boolean z;
    byte b;
    char c;
    short s;
    int i;
    long l;
    Object o;

    public static void main(String[] args) {
        System.out.println(sz + " " + sb + " " + (int) sc + " " + ss + " " + si + " " + sl + " " + sstr + " " + (sarr == null));
        PrimitiveDefaults d = new PrimitiveDefaults();
        System.out.println(d.z + " " + d.b + " " + (int) d.c + " " + d.s + " " + d.i + " " + d.l + " " + d.o);
        boolean[] zs = new boolean[2];
        byte[] bs = new byte[2];
        char[] cs = new char[2];
        short[] shs = new short[2];
        int[] is = new int[2];
        long[] ls = new long[2];
        String[] strs = new String[2];
        System.out.println(zs[1] + " " + bs[1] + " " + (int) cs[1] + " " + shs[1] + " " + is[1] + " " + ls[1] + " " + strs[1]);
        System.out.println(zs.length + bs.length + cs.length + shs.length + is.length + ls.length + strs.length);
        int[] zero = new int[0];
        System.out.println("empty " + zero.length);
        final int local;
        if (args.length > 100) local = 1; else local = 2;
        System.out.println("local " + local);
    }
}
