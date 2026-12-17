public class Inheritance {
    static class Animal {
        protected String name;
        static int created;

        Animal(String name) { this.name = name; created++; }

        String sound() { return "..."; }
        String describe() { return name + " says " + sound() + " and has " + legs() + " legs"; }
        int legs() { return 4; }
        public String toString() { return "Animal(" + name + ")"; }
    }

    static class Dog extends Animal {
        Dog(String name) { super(name); }
        String sound() { return "Woof"; }
    }

    static class Puppy extends Dog {
        Puppy(String name) { super(name + " jr"); }
        String sound() { return super.sound().toLowerCase() + "!"; }
        public String toString() { return "Puppy<" + super.toString() + ">"; }
    }

    static class Bird extends Animal {
        boolean flies;
        Bird(String name, boolean flies) { super(name); this.flies = flies; }
        String sound() { return flies ? "Tweet" : "Squawk"; }
        int legs() { return 2; }
        String describe() { return super.describe() + (flies ? " and flies" : " and walks"); }
    }

    static class Base {
        int x = 1;
        static String who() { return "Base"; }
        int getX() { return x; }
    }

    static class Derived extends Base {
        int x = 2;  // hides Base.x
        static String who() { return "Derived"; }
        int getX() { return x * 10 + super.x; }
    }

    public static void main(String[] args) {
        Animal[] zoo = {new Dog("Rex"), new Puppy("Rex"), new Bird("Tweety", true), new Bird("Pingu", false), new Animal("Thing")};
        for (Animal a : zoo) {
            System.out.println(a.describe());
            System.out.println("  toString: " + a);
        }
        System.out.println("created " + Animal.created);

        Base b = new Derived();
        Derived d = (Derived) b;
        System.out.println(b.x + " " + d.x + " " + b.getX() + " " + d.getX() + " " + ((Base) d).x);
        System.out.println(Base.who() + " " + Derived.who());
    }
}
