public class SwitchStatements {
    static String dense(int x) {
        switch (x) {
            case 0: return "zero";
            case 1: return "one";
            case 2: return "two";
            case 3: return "three";
            case 4: return "four";
            case 5: return "five";
            default: return "many";
        }
    }

    static int sparse(int x) {
        switch (x) {
            case -1000000: return 1;
            case -7: return 2;
            case 0: return 3;
            case 42: return 4;
            case 65536: return 5;
            case Integer.MAX_VALUE: return 6;
            case Integer.MIN_VALUE: return 7;
            default: return 0;
        }
    }

    static int fallthrough(int x) {
        int r = 0;
        switch (x) {
            case 1: r += 1;
            case 2: r += 10;
            case 3: r += 100; break;
            case 4: r += 1000;
            default: r += 10000;
        }
        return r;
    }

    static String days(String d) {
        switch (d) {
            case "sat":
            case "sun": return "weekend";
            case "mon": case "tue": case "wed": case "thu": case "fri": return "weekday";
            default: return "unknown";
        }
    }

    static int arrow(char c) {
        return switch (c) {
            case 'a', 'e', 'i', 'o', 'u' -> 1;
            case 'y' -> {
                int t = 5;
                yield t * 2;
            }
            default -> 0;
        };
    }

    static String collide(String s) {
        // "Aa" and "BB" have the same hashCode
        return switch (s) {
            case "Aa" -> "first";
            case "BB" -> "second";
            default -> "neither";
        };
    }

    public static void main(String[] args) {
        StringBuilder sb = new StringBuilder();
        for (int i = -1; i <= 7; i++) sb.append(dense(i)).append(' ');
        System.out.println(sb);
        int[] probes = {-1000000, -7, 0, 42, 65536, Integer.MAX_VALUE, Integer.MIN_VALUE, 1, 43, -8};
        sb.setLength(0);
        for (int p : probes) sb.append(sparse(p));
        System.out.println(sb);
        for (int i = 0; i <= 5; i++) System.out.print(fallthrough(i) + " ");
        System.out.println();
        String[] ds = {"mon", "sat", "sun", "fri", "xyz", ""};
        for (String d : ds) System.out.print(days(d) + " ");
        System.out.println();
        int vowels = 0;
        String text = "you only live twice yearly";
        for (int i = 0; i < text.length(); i++) vowels += arrow(text.charAt(i));
        System.out.println("vowel score " + vowels);
        System.out.println(collide("Aa") + " " + collide("BB") + " " + collide("Ab") + " " + ("Aa".hashCode() == "BB".hashCode()));
        long total = 0;
        for (int i = 0; i < 100000; i++) total += sparse(i % 50 - 8) + dense(i % 9).length();
        System.out.println(total);
    }
}
