public class TowersOfHanoi {
    static int moves;
    static StringBuilder log = new StringBuilder();

    static void solve(int n, char from, char to, char via) {
        if (n == 0) return;
        solve(n - 1, from, via, to);
        moves++;
        if (n >= 3) log.append(n).append(':').append(from).append("->").append(to).append(' ');
        solve(n - 1, via, to, from);
    }

    public static void main(String[] args) {
        for (int n = 1; n <= 12; n++) {
            moves = 0;
            solve(n, 'A', 'C', 'B');
            System.out.println(n + " disks: " + moves + " moves");
        }
        moves = 0;
        log.setLength(0);
        solve(5, 'L', 'R', 'M');
        System.out.println(log.toString());
    }
}
