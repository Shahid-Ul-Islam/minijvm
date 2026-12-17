public class InstanceofCasts {
    static class Vehicle { int wheels() { return 0; } }
    static class Car extends Vehicle { int wheels() { return 4; } }
    static class SportsCar extends Car { int topSpeed() { return 300; } }
    static class Bike extends Vehicle { int wheels() { return 2; } }
    interface Electric { int range(); }
    static class Tesla extends Car implements Electric { public int range() { return 500; } }

    static String classify(Object o) {
        if (o == null) return "null";
        if (o instanceof SportsCar s) return "sports car doing " + s.topSpeed();
        if (o instanceof Electric e) return "electric with range " + e.range();
        if (o instanceof Car) return "car";
        if (o instanceof Vehicle v) return "vehicle with " + v.wheels() + " wheels";
        if (o instanceof String str) return "string of length " + str.length();
        if (o instanceof int[] arr) return "int array of " + arr.length;
        if (o instanceof Object[] arr) return "object array of " + arr.length;
        return "something else";
    }

    public static void main(String[] args) {
        Object[] things = {new Car(), new SportsCar(), new Bike(), new Tesla(), "hello", new int[3], new String[2], new Vehicle[1],
                null, new Object(), new long[0]};
        for (Object o : things) System.out.println(classify(o));

        Vehicle v = new SportsCar();
        Car c = (Car) v;
        SportsCar sc = (SportsCar) c;
        System.out.println(c.wheels() + " " + sc.topSpeed());

        Object[] objs = new String[] {"a", "b"};
        String[] strs = (String[]) objs;
        System.out.println(strs.length + " " + (objs instanceof String[]) + " " + (objs instanceof Object[]));
        Object arr2 = new int[2][3];
        System.out.println((arr2 instanceof int[][]) + " " + (arr2 instanceof Object[]) + " " + (arr2 instanceof Object));
        Vehicle[] fleet = new Car[2];
        System.out.println((fleet instanceof Car[]) + " " + (fleet instanceof SportsCar[]));
    }
}
