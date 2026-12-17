public class Boxing {
    static int sum(Integer[] xs) {
        int s = 0;
        for (Integer x : xs) s += x;
        return s;
    }

    static Object pick(int i) {
        switch (i % 3) {
            case 0: return Integer.valueOf(i);
            case 1: return Long.valueOf(i * 1000000000L);
            default: return Character.valueOf((char) ('a' + i));
        }
    }

    public static void main(String[] args) {
        Integer a = 127, b = 127, c = 128, d = 128;
        System.out.println((a == b) + " " + (c == d) + " " + c.equals(d) + " " + (c.intValue() == d));
        Long la = 127L, lb = 127L, lc = 1000L, ld = 1000L;
        System.out.println((la == lb) + " " + (lc == ld) + " " + lc.equals(ld) + " " + la.equals(127) + " " + la.equals(127L));
        Integer[] xs = new Integer[10];
        for (int i = 0; i < xs.length; i++) xs[i] = i * i - 20;
        System.out.println("sum " + sum(xs));
        Integer counter = 0;
        for (int i = 0; i < 1000; i++) counter++;
        System.out.println("counter " + counter + " " + counter.hashCode() + " " + Integer.valueOf(-5).hashCode());
        for (int i = 0; i < 6; i++) {
            Object o = pick(i);
            String kind = o instanceof Integer ? "Integer" : o instanceof Long ? "Long" : o instanceof Character ? "Character" : "?";
            System.out.println(i + " -> " + o + " (" + kind + ")");
        }
        System.out.println(Integer.parseInt("-2147483648") + " " + Integer.valueOf("123") + " " + Long.parseLong("9223372036854775807")
                + " " + Integer.parseInt("+42") + " " + Integer.parseInt("ff", 16) + " " + Integer.parseInt("-1010", 2));
        System.out.println(Integer.compare(3, 7) + " " + Integer.max(-1, -9) + " " + Integer.min(-1, -9) + " " + Integer.sum(4, 5)
                + " " + Long.max(1L, 2L));
        Integer x = 1000;
        long widened = x;
        int y = x + 1;
        System.out.println(widened + " " + y + " " + x.compareTo(999) + " " + x.longValue() + " " + x.byteValue() + " " + x.shortValue());
        Comparable<Integer> cmp = 5;
        System.out.println(cmp.compareTo(9));
    }
}
