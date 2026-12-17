// Short.MAX_VALUE and friends are compile-time constants inlined by javac, so
// java.lang.Short (which minilib does not provide) is never loaded.
public class ByteShortCasts {
    public static void main(String[] args) {
        byte b = 127;
        b++;
        System.out.println("byte overflow " + b);
        b = (byte) 200;
        System.out.println((byte) 200 + " " + b + " " + (b & 0xff) + " " + (b >> 1) + " " + (b >>> 28) + " " + (byte) (b >>> 1));
        short s = Short.MAX_VALUE;
        s += 10;
        System.out.println("short overflow " + s);
        s = (short) 0x12345;
        System.out.println(s + " " + (short) -40000 + " " + (short) 65535 + " " + (int) (short) 32768);
        byte acc = 0;
        for (int i = 0; i < 300; i++) acc += 7;
        System.out.println("byte acc " + acc);
        short sacc = 1;
        for (int i = 0; i < 20; i++) sacc *= 3;
        System.out.println("short acc " + sacc);
        int big = 0x7fffffff;
        System.out.println((byte) big + " " + (short) big + " " + (char) big + 0 + " " + (int) (char) big);
        long l = 0x1234_5678_9abc_def0L;
        System.out.println((byte) l + " " + (short) l + " " + (int) l + " " + (int) (char) l);
        byte[] data = new byte[8];
        for (int i = 0; i < data.length; i++) data[i] = (byte) (i * 45);
        int checksum = 0;
        for (byte x : data) checksum = checksum * 31 + x;
        System.out.println("checksum " + checksum);
        short[] ss = {Short.MIN_VALUE, -1, 0, 1, 32767};
        long total = 0;
        for (short x : ss) total += x;
        System.out.println("total " + total);
        b = -1;
        b >>>= 4;  // promoted to int, shifted, narrowed back: still -1
        System.out.println("b >>>= 4 -> " + b);
        s = -1;
        s >>>= 10;
        System.out.println("s >>>= 10 -> " + s);
        char c = 'A';
        c *= 2;
        System.out.println((int) c);
        int i = (byte) 0x80 + (short) 0x8000 + (char) 0x8000;
        System.out.println(i);
    }
}

