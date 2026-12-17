public class DeepHierarchy {
    static class L0 {
        String name() { return "L0"; }
        int level() { return 0; }
        String chain() { return name(); }
        int sum() { return level(); }
    }
    static class L1 extends L0 {
        int level() { return 1; }
        String chain() { return super.chain() + ">L1"; }
        int sum() { return level() + super.sum(); }
    }
    static class L2 extends L1 {
        String name() { return "L2-named"; }
        int level() { return 2; }
        int sum() { return level() + super.sum(); }
    }
    static class L3 extends L2 {
        String chain() { return super.chain() + ">L3"; }
    }
    static class L4 extends L3 {
        int level() { return 4; }
        String chain() { return super.chain() + ">L4"; }
        int sum() { return level() * 100 + super.sum(); }
    }
    static class L5 extends L4 {
        final String name() { return "L5-final"; }
    }

    public static void main(String[] args) {
        L0[] all = {new L0(), new L1(), new L2(), new L3(), new L4(), new L5()};
        for (L0 x : all) {
            System.out.println(x.name() + " level=" + x.level() + " chain=" + x.chain() + " sum=" + x.sum()
                    + " isL2=" + (x instanceof L2) + " isL4=" + (x instanceof L4));
        }
        long total = 0;
        for (int i = 0; i < 20000; i++) total += all[i % all.length].sum();
        System.out.println("total " + total);
    }
}
