public class AbstractShapes {
    abstract static class Shape {
        private static int nextId = 1;
        final int id;

        Shape() { id = nextId++; }

        abstract long area();
        abstract long perimeter();
        String kind() { return "shape"; }

        final String summary() { return "#" + id + " " + kind() + " area=" + area() + " perimeter=" + perimeter(); }
    }

    static class Rect extends Shape {
        final int w, h;
        Rect(int w, int h) { this.w = w; this.h = h; }
        long area() { return (long) w * h; }
        long perimeter() { return 2L * (w + h); }
        String kind() { return "rect " + w + "x" + h; }
    }

    static class Square extends Rect {
        Square(int s) { super(s, s); }
        String kind() { return "square " + w; }
    }

    static class Triangle extends Shape {
        final int a, b, c;
        Triangle(int a, int b, int c) { this.a = a; this.b = b; this.c = c; }
        long perimeter() { return a + b + c; }
        long area() {
            // Heron's formula squared, times 16, to stay in integers.
            long s = a + b + c;
            return s * (-a + b + c) * (a - b + c) * (a + b - c);
        }
    }

    static long totalArea(Shape[] shapes) {
        long t = 0;
        for (Shape s : shapes) t += s.area();
        return t;
    }

    public static void main(String[] args) {
        Shape[] shapes = {new Rect(3, 4), new Square(5), new Triangle(3, 4, 5), new Rect(100000, 100000), new Square(1)};
        for (Shape s : shapes) System.out.println(s.summary());
        System.out.println("total " + totalArea(shapes));
        int squares = 0, rects = 0;
        for (Shape s : shapes) {
            if (s instanceof Square) squares++;
            if (s instanceof Rect) rects++;
        }
        System.out.println(squares + " squares, " + rects + " rects");
    }
}
