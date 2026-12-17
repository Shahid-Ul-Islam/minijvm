public class Interfaces {
    interface Visitor {
        int OFFSET = 1000;  // compile-time constant, inlined by javac
        int visit(int value);
    }

    interface Named {
        String name();
    }

    interface Pipeline extends Visitor, Named {
        int stages();
    }

    static class Doubler implements Pipeline {
        public int visit(int v) { return v * 2; }
        public String name() { return "doubler"; }
        public int stages() { return 1; }
    }

    static class AddN implements Visitor, Named {
        final int n;
        AddN(int n) { this.n = n; }
        public int visit(int v) { return v + n; }
        public String name() { return "add" + n; }
    }

    static class Chain implements Pipeline {
        final Visitor[] parts;
        Chain(Visitor... parts) { this.parts = parts; }
        public int visit(int v) {
            for (Visitor p : parts) v = p.visit(v);
            return v;
        }
        public String name() {
            StringBuilder sb = new StringBuilder("chain(");
            for (int i = 0; i < parts.length; i++) {
                if (i > 0) sb.append(',');
                sb.append(parts[i] instanceof Named ? ((Named) parts[i]).name() : "?");
            }
            return sb.append(')').toString();
        }
        public int stages() { return parts.length; }
    }

    static int apply(Visitor v, int x) { return v.visit(x) + Visitor.OFFSET; }

    public static void main(String[] args) {
        Visitor anon = new Visitor() {
            public int visit(int v) { return -v; }
        };
        Pipeline c = new Chain(new Doubler(), new AddN(3), anon, new Doubler());
        System.out.println(c.name() + " stages=" + c.stages() + " -> " + c.visit(5) + " " + apply(c, 7));
        Named[] named = {new Doubler(), new AddN(-4), c};
        for (Named n : named) {
            String extra = n instanceof Pipeline ? " pipeline of " + ((Pipeline) n).stages() : "";
            System.out.println(n.name() + extra + " visits 10 -> " + ((Visitor) n).visit(10));
        }
        Object o = anon;
        System.out.println((o instanceof Visitor) + " " + (o instanceof Named) + " " + (o instanceof Pipeline));
    }
}
