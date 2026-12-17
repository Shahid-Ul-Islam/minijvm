public class UncaughtArrayIndex {
    public static void main(String[] args) {
        int[] data = new int[5];
        for (int i = 0; i <= data.length; i++) {
            data[i] = i * i;
            System.out.println("data[" + i + "] = " + data[i]);
        }
    }
}
