public class Generics {
    static class Box<T> {
        private T value;
        Box(T value) { this.value = value; }
        T get() { return value; }
        void set(T v) { value = v; }
        <R> Box<R> map(Mapper<T, R> f) { return new Box<>(f.apply(value)); }
    }

    interface Mapper<A, B> {
        B apply(A a);
    }

    static class Version implements Comparable<Version> {
        final int major, minor;
        Version(int major, int minor) { this.major = major; this.minor = minor; }
        public int compareTo(Version o) { return major != o.major ? Integer.compare(major, o.major) : Integer.compare(minor, o.minor); }
        public String toString() { return major + "." + minor; }
    }

    static <T extends Comparable<T>> T max(T[] items) {
        T best = items[0];
        for (T t : items) if (t.compareTo(best) > 0) best = t;
        return best;
    }

    static <T extends Comparable<T>> void sort(T[] a) {
        for (int i = 1; i < a.length; i++) {
            T v = a[i];
            int j = i - 1;
            while (j >= 0 && a[j].compareTo(v) > 0) { a[j + 1] = a[j]; j--; }
            a[j + 1] = v;
        }
    }

    static class Stack<E> {
        private Object[] items = new Object[4];
        private int size;
        void push(E e) {
            if (size == items.length) {
                Object[] n = new Object[size * 2];
                System.arraycopy(items, 0, n, 0, size);
                items = n;
            }
            items[size++] = e;
        }
        @SuppressWarnings("unchecked")
        E pop() { return (E) items[--size]; }
        boolean isEmpty() { return size == 0; }
    }

    public static void main(String[] args) {
        Box<String> b = new Box<>("hello");
        Box<Integer> len = b.map(new Mapper<String, Integer>() {
            public Integer apply(String s) { return s.length(); }
        });
        System.out.println(b.get() + " " + len.get());
        len.set(len.get() * 1000);
        System.out.println(len.get());

        Version[] vs = {new Version(1, 10), new Version(2, 0), new Version(1, 2), new Version(0, 99), new Version(2, 0)};
        System.out.println("max " + max(vs));
        sort(vs);
        StringBuilder sb = new StringBuilder();
        for (Version v : vs) sb.append(v).append(' ');
        System.out.println(sb);

        String[] words = {"pear", "apple", "fig", "banana", "cherry"};
        sort(words);
        System.out.println(words[0] + " " + words[words.length - 1] + " max " + max(words));

        Integer[] nums = {5, -3, 1000, 127, -128, 42};
        sort(nums);
        sb.setLength(0);
        for (Integer n : nums) sb.append(n).append(' ');
        System.out.println(sb + "max " + max(nums));

        Stack<Long> st = new Stack<>();
        for (long i = 1; i <= 10; i++) st.push(i * i * i);
        long total = 0;
        while (!st.isEmpty()) total += st.pop();
        System.out.println("total " + total);
    }
}
