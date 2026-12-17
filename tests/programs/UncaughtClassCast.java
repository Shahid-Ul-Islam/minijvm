public class UncaughtClassCast {
    public static void main(String[] args) {
        Object[] things = {"a string", Integer.valueOf(5), "another"};
        for (Object o : things) {
            String s = (String) o;
            System.out.println("got " + s);
        }
    }
}
