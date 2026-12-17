public class BooleanLogic {
    static int calls;

    static boolean t(String tag) { calls++; System.out.print(tag); return true; }
    static boolean f(String tag) { calls++; System.out.print(tag); return false; }

    public static void main(String[] args) {
        boolean r1 = f("a") && t("b");
        boolean r2 = t("c") || f("d");
        boolean r3 = f("e") & t("f");
        boolean r4 = t("g") | f("h");
        boolean r5 = t("i") ^ t("j");
        System.out.println();
        System.out.println(r1 + " " + r2 + " " + r3 + " " + r4 + " " + r5 + " calls=" + calls);
        boolean[] table = {false, true};
        for (boolean a : table)
            for (boolean b : table)
                System.out.println(a + " " + b + " and=" + (a && b) + " or=" + (a || b) + " xor=" + (a ^ b) + " eq=" + (a == b)
                        + " not=" + !a + " impl=" + (!a || b));
        boolean flag = false;
        flag |= true;
        flag &= true;
        flag ^= true;
        System.out.println("compound " + flag);
        int count = 0;
        for (int i = 0; i < 100; i++) {
            boolean div3 = i % 3 == 0, div5 = i % 5 == 0;
            if (div3 != div5) count++;
        }
        System.out.println("exactly one of 3,5: " + count);
        boolean last = count > 50;
        System.out.println(last + " " + (last ? "yes" : "no"));
    }
}
