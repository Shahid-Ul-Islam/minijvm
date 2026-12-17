public class StaticInitOrder {
    static StringBuilder log = new StringBuilder();

    static int note(String s, int v) {
        log.append(s).append(' ');
        return v;
    }

    static class A {
        static int a = note("A.a", 1);
        static { note("A.static", 0); }
        static final int CONST = 42;            // constant: reading it does not initialise A
        static final String NAME = "A-name";    // also a constant
        static int twice() { return note("A.twice", a * 2); }
    }

    static class B extends A {
        static int b = note("B.b", a + 10);
        static { note("B.static", 0); }
    }

    static class C extends B {
        static { note("C.static", 0); }
        static int c = note("C.c", b + 100);
        C() { note("C()", 0); }
    }

    static class Lazy {
        static { note("Lazy.static", 0); }
        static int value = 7;
    }

    static class Holder {
        static final Holder INSTANCE = new Holder();
        static int counter = 5;   // runs after INSTANCE was built
        final int seen;
        Holder() { seen = counter; counter++; }
    }

    static class Cycle1 {
        static int x = note("Cycle1.x", Cycle2.y + 1);
    }

    static class Cycle2 {
        static int y = note("Cycle2.y", Cycle1.x + 10);
    }

    interface Config {
        int LIMIT = note("Config.LIMIT", 99);  // not a constant: initialises Config
    }

    static class Impl implements Config {
        static { note("Impl.static", 0); }
    }

    public static void main(String[] args) {
        note("main", 0);
        System.out.println("CONST " + A.CONST + " " + A.NAME);
        System.out.println(log);
        System.out.println("B.a via subclass = " + B.a);   // initialises A only
        System.out.println(log);
        System.out.println("B.b = " + B.b);
        System.out.println(log);
        new C();
        new C();
        System.out.println(log);
        System.out.println("twice " + C.twice());
        System.out.println(log);
        System.out.println("lazy " + Lazy.value);
        System.out.println(log);
        System.out.println("holder " + Holder.INSTANCE.seen + " " + Holder.counter);
        System.out.println("cycle " + Cycle1.x + " " + Cycle2.y);
        new Impl();
        System.out.println(log);
        System.out.println("limit " + Config.LIMIT);
        System.out.println(log);
    }
}
