public class ArrayCopyClone {
    static class Point implements Cloneable {
        int x, y;
        int[] tags = {1, 2};
        Point(int x, int y) { this.x = x; this.y = y; }
        Point copy() {
            try {
                return (Point) clone();
            } catch (CloneNotSupportedException e) {
                return null;
            }
        }
    }

    static String str(int[] a) {
        StringBuilder sb = new StringBuilder("[");
        for (int i = 0; i < a.length; i++) sb.append(i == 0 ? "" : ",").append(a[i]);
        return sb.append(']').toString();
    }

    public static void main(String[] args) {
        int[] a = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
        System.arraycopy(a, 0, a, 3, 5);   // overlapping, forward
        System.out.println(str(a));
        int[] b = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
        System.arraycopy(b, 4, b, 1, 6);   // overlapping, backward
        System.out.println(str(b));
        int[] c = a.clone();
        c[0] = 99;
        System.out.println(str(a) + " " + str(c) + " " + (a != c));
        long[] longs = {Long.MAX_VALUE, -1};
        long[] lc = longs.clone();
        char[] chars = "copy".toCharArray();
        char[] cc = new char[6];
        System.arraycopy(chars, 1, cc, 2, 3);
        System.out.println(lc[0] + " " + lc.length + " " + (int) cc[0] + new String(cc, 2, 3));
        String[][] grid = {{"a", "b"}, {"c", "d"}};
        String[][] shallow = grid.clone();
        shallow[0][0] = "changed";
        shallow[1] = new String[] {"new"};
        System.out.println(grid[0][0] + " " + grid[1][0] + " " + shallow[1][0]);
        Object[] objs = new Object[4];
        String[] src = {"w", "x", "y"};
        System.arraycopy(src, 0, objs, 1, 3);
        System.out.println(objs[0] + " " + objs[1] + objs[2] + objs[3]);
        Point p = new Point(3, 4);
        Point q = p.copy();
        q.x = 30;
        q.tags[0] = 100;
        System.out.println(p.x + " " + q.x + " " + q.y + " " + p.tags[0] + " " + (p.tags == q.tags));
        boolean[] flags = {true, false, true};
        boolean[] fc = flags.clone();
        byte[] bytes = {-1, 2};
        short[] shorts = {-3};
        System.out.println(fc[2] + " " + bytes.clone()[0] + " " + shorts.clone()[0]);
        int[] big = new int[100000];
        for (int i = 0; i < big.length; i++) big[i] = i;
        int[] bigCopy = new int[100000];
        System.arraycopy(big, 0, bigCopy, 0, big.length);
        long s = 0;
        for (int v : bigCopy) s += v;
        System.out.println("sum " + s);
    }
}
