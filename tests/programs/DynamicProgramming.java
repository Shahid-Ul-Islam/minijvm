public class DynamicProgramming {
    static int lcs(String a, String b) {
        int[][] dp = new int[a.length() + 1][b.length() + 1];
        for (int i = 1; i <= a.length(); i++)
            for (int j = 1; j <= b.length(); j++)
                dp[i][j] = a.charAt(i - 1) == b.charAt(j - 1) ? dp[i - 1][j - 1] + 1 : Math.max(dp[i - 1][j], dp[i][j - 1]);
        return dp[a.length()][b.length()];
    }

    static int editDistance(String a, String b) {
        int[] prev = new int[b.length() + 1], cur = new int[b.length() + 1];
        for (int j = 0; j <= b.length(); j++) prev[j] = j;
        for (int i = 1; i <= a.length(); i++) {
            cur[0] = i;
            for (int j = 1; j <= b.length(); j++) {
                int cost = a.charAt(i - 1) == b.charAt(j - 1) ? 0 : 1;
                cur[j] = Math.min(Math.min(prev[j] + 1, cur[j - 1] + 1), prev[j - 1] + cost);
            }
            int[] t = prev; prev = cur; cur = t;
        }
        return prev[b.length()];
    }

    static long knapsack(int[] w, int[] v, int cap) {
        long[] best = new long[cap + 1];
        for (int i = 0; i < w.length; i++)
            for (int c = cap; c >= w[i]; c--) best[c] = Math.max(best[c], best[c - w[i]] + v[i]);
        return best[cap];
    }

    static long coinWays(int[] coins, int amount) {
        long[] ways = new long[amount + 1];
        ways[0] = 1;
        for (int coin : coins)
            for (int a = coin; a <= amount; a++) ways[a] += ways[a - coin];
        return ways[amount];
    }

    static int lis(int[] a) {
        int[] tails = new int[a.length];
        int size = 0;
        for (int x : a) {
            int lo = 0, hi = size;
            while (lo < hi) {
                int mid = (lo + hi) >>> 1;
                if (tails[mid] < x) lo = mid + 1; else hi = mid;
            }
            tails[lo] = x;
            if (lo == size) size++;
        }
        return size;
    }

    static long[][] memo = new long[40][40];

    static long paths(int r, int c) {
        if (r == 0 || c == 0) return 1;
        if (memo[r][c] != 0) return memo[r][c];
        return memo[r][c] = paths(r - 1, c) + paths(r, c - 1);
    }

    public static void main(String[] args) {
        System.out.println("lcs " + lcs("AGGTAB", "GXTXAYB") + " " + lcs("the quick brown fox", "a quick brown dog jumps"));
        System.out.println("edit " + editDistance("kitten", "sitting") + " " + editDistance("", "abc") + " "
                + editDistance("intention", "execution"));
        int[] w = {12, 7, 11, 8, 9, 6, 15, 4, 3, 10}, v = {24, 13, 23, 15, 16, 11, 30, 7, 5, 19};
        System.out.println("knapsack " + knapsack(w, v, 26) + " " + knapsack(w, v, 50));
        System.out.println("coins " + coinWays(new int[] {1, 2, 5, 10, 20, 50, 100, 200}, 200) + " "
                + coinWays(new int[] {3, 7, 11}, 1000));
        int[] seq = new int[500];
        int x = 17;
        for (int i = 0; i < seq.length; i++) { x = (x * 1103 + 7) % 1009; seq[i] = x; }
        System.out.println("lis " + lis(seq) + " " + lis(new int[] {10, 9, 2, 5, 3, 7, 101, 18}));
        System.out.println("grid paths " + paths(16, 16) + " " + paths(33, 33));
    }
}
