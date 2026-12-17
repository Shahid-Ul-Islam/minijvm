public class Arrays2D {
    static long[][] multiply(long[][] a, long[][] b) {
        int n = a.length, m = b[0].length, k = b.length;
        long[][] c = new long[n][m];
        for (int i = 0; i < n; i++)
            for (int j = 0; j < m; j++) {
                long s = 0;
                for (int t = 0; t < k; t++) s += a[i][t] * b[t][j];
                c[i][j] = s;
            }
        return c;
    }

    static int[][] transpose(int[][] a) {
        int[][] t = new int[a[0].length][a.length];
        for (int i = 0; i < a.length; i++)
            for (int j = 0; j < a[0].length; j++) t[j][i] = a[i][j];
        return t;
    }

    static String show(int[][] a) {
        StringBuilder sb = new StringBuilder();
        for (int[] row : a) {
            for (int v : row) sb.append(v).append(' ');
            sb.append("/ ");
        }
        return sb.toString();
    }

    public static void main(String[] args) {
        int[][] grid = new int[4][6];
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 6; j++) grid[i][j] = i * 10 + j;
        System.out.println(show(grid));
        System.out.println(show(transpose(grid)));

        int[][] jagged = new int[5][];
        for (int i = 0; i < jagged.length; i++) {
            jagged[i] = new int[i + 1];
            jagged[i][0] = jagged[i][i] = 1;
            for (int j = 1; j < i; j++) jagged[i][j] = jagged[i - 1][j - 1] + jagged[i - 1][j];
        }
        System.out.println("pascal " + show(jagged));

        long[][] fibm = {{1, 1}, {1, 0}};
        long[][] r = {{1, 0}, {0, 1}};
        for (int i = 0; i < 90; i++) r = multiply(r, fibm);
        System.out.println("fib(90) = " + r[0][1]);

        char[][][] cube = new char[3][4][5];
        for (int x = 0; x < 3; x++)
            for (int y = 0; y < 4; y++)
                for (int z = 0; z < 5; z++) cube[x][y][z] = (char) ('a' + (x + y + z) % 26);
        System.out.println(new String(cube[2][3]) + " " + cube.length + " " + cube[0].length + " " + cube[0][0].length);

        boolean[][] flags = new boolean[3][3];
        flags[1][1] = true;
        byte[][] bytes = {{1, -2}, {127, -128}};
        short[][] shorts = new short[2][2];
        shorts[1][0] = (short) 70000;
        long[][][] longs = new long[2][2][2];
        longs[1][1][1] = Long.MIN_VALUE;
        String[][] names = {{"a", "b"}, {"c"}};
        System.out.println(flags[1][1] + " " + flags[0][2] + " " + bytes[1][1] + " " + shorts[1][0] + " " + longs[1][1][1] + " "
                + names[1][0] + names[0].length);

        int[][] empty = new int[3][0];
        System.out.println(empty.length + " " + empty[2].length);
        int[][][] partial = new int[2][3][];
        System.out.println(partial[1][2] == null);
    }
}
