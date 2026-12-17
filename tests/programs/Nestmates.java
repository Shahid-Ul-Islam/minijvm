public class Nestmates {
    private int secret = 7;
    private static int staticSecret = 11;

    private int twice() { return secret * 2; }
    private static String tag(String s) { return "<" + s + ">"; }

    class Inner {
        private int own = 3;
        int peek() { return secret + twice() + staticSecret; }   // private outer members
    }

    static class Nested {
        private long hidden = 100L;
        String touch(Nestmates outer) {
            outer.secret++;                                       // private field of another instance
            return tag("nested saw " + outer.twice());            // private static + private instance method
        }
    }

    // Unqualified creation: 'outer.new Inner()' would make javac call
    // java.util.Objects.requireNonNull, which minilib does not provide.
    Inner makeInner() { return new Inner(); }

    int readInner(Inner in) { return in.own; }                     // outer reads inner's private
    long readNested(Nested n) { return n.hidden; }

    public static void main(String[] args) {
        Nestmates o = new Nestmates();
        Inner in = o.makeInner();
        System.out.println(in.peek() + " " + o.readInner(in));
        Nested n = new Nested();
        System.out.println(n.touch(o) + " " + o.secret + " " + o.readNested(n));
        staticSecret = 1;
        System.out.println(in.peek());
    }
}
