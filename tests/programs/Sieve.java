public class Sieve {
    public static void main(String[] args) {
        int n = 200000;
        boolean[] composite = new boolean[n + 1];
        int count = 0;
        long sum = 0;
        for (int i = 2; i <= n; i++) {
            if (composite[i]) continue;
            count++;
            sum += i;
            for (long j = (long) i * i; j <= n; j += i) composite[(int) j] = true;
        }
        System.out.println("primes below " + n + ": " + count + ", sum " + sum);
        StringBuilder sb = new StringBuilder();
        for (int i = 2, shown = 0; shown < 25; i++) if (!composite[i]) { sb.append(i).append(' '); shown++; }
        System.out.println(sb);
        int twin = 0;
        for (int i = 3; i + 2 <= n; i += 2) if (!composite[i] && !composite[i + 2]) twin++;
        System.out.println("twin pairs " + twin);
        int gap = 0, at = 0, prev = 2;
        for (int i = 3; i <= n; i++) {
            if (!composite[i]) {
                if (i - prev > gap) { gap = i - prev; at = prev; }
                prev = i;
            }
        }
        System.out.println("largest gap " + gap + " after " + at);
    }
}
