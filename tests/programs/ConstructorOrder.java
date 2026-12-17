public class ConstructorOrder {
    static StringBuilder log = new StringBuilder();

    static int log(String s) {
        log.append(s).append(' ');
        return s.length();
    }

    static class Parent {
        int p1 = log("Parent.p1");
        { log("Parent.init-block"); }
        int p2;

        Parent() {
            this(log("Parent()"));
            log("Parent()-end");
        }

        Parent(int x) {
            log("Parent(int)");
            p2 = x;
            describe();
        }

        void describe() { log("Parent.describe"); }
    }

    static class Child extends Parent {
        int c1 = log("Child.c1");
        String label = "set";
        { log("Child.init-block"); }

        Child() {
            super();
            log("Child()");
        }

        Child(String s) {
            this();
            log("Child(String)=" + s);
        }

        void describe() { log("Child.describe:label=" + label + ",c1=" + c1); }
    }

    public static void main(String[] args) {
        new Parent();
        System.out.println(log);
        log.setLength(0);
        Child c = new Child();
        System.out.println(log);
        log.setLength(0);
        new Child("x");
        System.out.println(log);
        System.out.println(c.p1 + " " + c.p2 + " " + c.c1 + " " + c.label);
    }
}
