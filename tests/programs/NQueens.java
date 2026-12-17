public class NQueens {
    static int solutions;
    static int[] first;

    static void place(int row, int n, int[] cols, boolean[] used, boolean[] d1, boolean[] d2) {
        if (row == n) {
            if (solutions++ == 0) first = cols.clone();
            return;
        }
        for (int c = 0; c < n; c++) {
            if (used[c] || d1[row + c] || d2[row - c + n - 1]) continue;
            used[c] = d1[row + c] = d2[row - c + n - 1] = true;
            cols[row] = c;
            place(row + 1, n, cols, used, d1, d2);
            used[c] = d1[row + c] = d2[row - c + n - 1] = false;
        }
    }

    public static void main(String[] args) {
        for (int n = 1; n <= 9; n++) {
            solutions = 0;
            first = null;
            place(0, n, new int[n], new boolean[n], new boolean[2 * n], new boolean[2 * n]);
            System.out.println(n + " queens: " + solutions + " solutions");
            if (n == 8) {
                for (int r = 0; r < n; r++) {
                    StringBuilder row = new StringBuilder();
                    for (int c = 0; c < n; c++) row.append(first[r] == c ? 'Q' : '.');
                    System.out.println("  " + row);
                }
            }
        }
    }
}
