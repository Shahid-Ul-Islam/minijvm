public class MathMethods {
    public static void main(String[] args) {
        int[] xs = {-7, 7, 0, Integer.MIN_VALUE, Integer.MAX_VALUE, -1};
        int[] ys = {3, -3, 2, -1, 1000000007};
        for (int x : xs) {
            StringBuilder sb = new StringBuilder(x + ":");
            sb.append(" abs=").append(Math.abs(x));
            for (int y : ys) {
                sb.append(" [").append(y).append(' ').append(Math.floorDiv(x, y)).append(' ').append(Math.floorMod(x, y))
                        .append(' ').append(x / y).append(' ').append(x % y).append(' ').append(Math.max(x, y)).append(' ')
                        .append(Math.min(x, y)).append(']');
            }
            System.out.println(sb);
        }
        long[] ls = {-10000000000L, 10000000000L, Long.MIN_VALUE};
        for (long l : ls) {
            System.out.println(l + " " + Math.abs(l) + " " + Math.floorDiv(l, 7L) + " " + Math.floorMod(l, 7L) + " "
                    + Math.floorMod(l, 7) + " " + Math.max(l, 0L) + " " + Math.min(l, 0L));
        }
        System.out.println(Math.addExact(2000000000, 100000000 - 2000000000) + " " + Math.multiplyExact(46340, 46340) + " "
                + Math.subtractExact(-5, 6) + " " + Math.negateExact(5) + " " + Math.toIntExact(123456789L) + " "
                + Math.multiplyExact(3000000000L, 3L) + " " + Math.incrementExact(41) + " " + Math.decrementExact(-41));
        System.out.println(Math.addExact(Long.MAX_VALUE - 1, 1L) + " " + Math.multiplyExact(-1L, Long.MAX_VALUE));
        System.out.println("now overflowing:");
        System.out.println(Math.multiplyExact(65536, 65536));
    }
}
