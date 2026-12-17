public class GameOfLife {
    static boolean[][] step(boolean[][] g) {
        int h = g.length, w = g[0].length;
        boolean[][] n = new boolean[h][w];
        for (int r = 0; r < h; r++)
            for (int c = 0; c < w; c++) {
                int live = 0;
                for (int dr = -1; dr <= 1; dr++)
                    for (int dc = -1; dc <= 1; dc++) {
                        if (dr == 0 && dc == 0) continue;
                        int rr = (r + dr + h) % h, cc = (c + dc + w) % w;
                        if (g[rr][cc]) live++;
                    }
                n[r][c] = g[r][c] ? (live == 2 || live == 3) : live == 3;
            }
        return n;
    }

    static String render(boolean[][] g) {
        StringBuilder sb = new StringBuilder();
        for (boolean[] row : g) {
            for (boolean cell : row) sb.append(cell ? '#' : '.');
            sb.append('\n');
        }
        return sb.toString();
    }

    static int population(boolean[][] g) {
        int p = 0;
        for (boolean[] row : g) for (boolean cell : row) if (cell) p++;
        return p;
    }

    public static void main(String[] args) {
        boolean[][] g = new boolean[12][20];
        int[][] glider = {{0, 1}, {1, 2}, {2, 0}, {2, 1}, {2, 2}};
        for (int[] p : glider) g[p[0]][p[1]] = true;
        int[][] blinker = {{6, 10}, {6, 11}, {6, 12}};
        for (int[] p : blinker) g[p[0]][p[1]] = true;
        g[9][15] = g[9][16] = g[10][15] = g[10][16] = true;  // block
        System.out.print(render(g));
        for (int gen = 1; gen <= 30; gen++) {
            g = step(g);
            if (gen % 10 == 0) {
                System.out.println("generation " + gen + " population " + population(g));
                System.out.print(render(g));
            }
        }
    }
}
