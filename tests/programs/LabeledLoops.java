public class LabeledLoops {
    public static void main(String[] args) {
        int found = -1;
        search:
        for (int i = 2; i < 100; i++) {
            for (int j = 2; j < i; j++) {
                if (i % j == 0) continue search;
            }
            if (i > 50) { found = i; break search; }
        }
        System.out.println("first prime over 50: " + found);
        StringBuilder sb = new StringBuilder();
        outer:
        for (int i = 0; i < 5; i++) {
            int j = 0;
            while (true) {
                if (j > i) continue outer;
                if (i + j == 6) break outer;
                sb.append(i).append(j).append(' ');
                j++;
            }
        }
        System.out.println(sb);
        int n = 0, k = 0;
        do { n += k; k++; } while (k < 10);
        System.out.println("do-while " + n);
        int x = 27, steps = 0;
        while (x != 1) { x = (x % 2 == 0) ? x / 2 : 3 * x + 1; steps++; }
        System.out.println("collatz(27) steps " + steps);
        int ternary = 0;
        for (int i = -3; i <= 3; i++) ternary += i < 0 ? -1 : i == 0 ? 0 : i > 2 ? 100 : 1;
        System.out.println("ternary " + ternary);
        long total = 0;
        for (int i = 0, j = 100; i < j; i += 3, j -= 2) total += (long) i * j;
        System.out.println("two vars " + total);
        int count = 0;
        for (;;) { if (++count >= 17) break; }
        System.out.println("forever " + count);
    }
}
