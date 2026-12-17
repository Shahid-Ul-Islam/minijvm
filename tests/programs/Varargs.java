public class Varargs {
    static int sum(int... xs) {
        int s = 0;
        for (int x : xs) s += x;
        return s;
    }

    static String join(String sep, String... parts) {
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < parts.length; i++) {
            if (i > 0) sb.append(sep);
            sb.append(parts[i]);
        }
        return sb.toString();
    }

    static long product(long first, long... rest) {
        long p = first;
        for (long r : rest) p *= r;
        return p;
    }

    static int count(Object... items) { return items == null ? -1 : items.length; }

    public static void main(String[] args) {
        System.out.println(sum() + " " + sum(1) + " " + sum(1, 2, 3) + " " + sum(new int[] {10, 20}));
        System.out.println(join("-") + "|" + join(", ", "a", "b", "c") + "|" + join("", "x"));
        System.out.println(product(5) + " " + product(2, 3, 4) + " " + product(-1, 1000000000L, 1000000000L));
        System.out.println(count() + " " + count("a", 1, 'c') + " " + count((Object[]) null) + " " + count((Object) null)
                + " " + count(new String[] {"p", "q"}));
    }
}
