public class InnerClasses {
    private int counter = 100;
    private static int instances;

    class Incrementer {
        final int step;
        Incrementer(int step) { this.step = step; }
        int bump() { counter += step; return counter; }
    }

    static class Pair {
        final int first, second;
        Pair(int f, int s) { first = f; second = s; }
        Pair swap() { return new Pair(second, first); }
        public String toString() { return "(" + first + ", " + second + ")"; }
    }

    interface Counter {
        int next();
    }

    InnerClasses() { instances++; }

    Counter countdown(final int from) {
        return new Counter() {
            int n = from;
            public int next() { return n-- + counter * 0; }
        };
    }

    int useInner() {
        Incrementer a = new Incrementer(5);
        Incrementer b = new Incrementer(-2);
        a.bump();
        b.bump();
        return a.bump();
    }

    static Counter fibs() {
        class Fib implements Counter {
            int a = 0, b = 1;
            public int next() {
                int r = a;
                int t = a + b;
                a = b;
                b = t;
                return r;
            }
        }
        return new Fib();
    }

    public static void main(String[] args) {
        InnerClasses outer = new InnerClasses();
        System.out.println("inner " + outer.useInner() + " counter " + outer.counter);
        Pair p = new Pair(1, 2);
        System.out.println(p + " " + p.swap() + " " + p.swap().swap());
        Counter c = outer.countdown(5);
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < 7; i++) sb.append(c.next()).append(' ');
        System.out.println(sb);
        Counter f = fibs();
        sb.setLength(0);
        for (int i = 0; i < 15; i++) sb.append(f.next()).append(' ');
        System.out.println(sb);
        new InnerClasses();
        System.out.println("instances " + instances);
    }
}
