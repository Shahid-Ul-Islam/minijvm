public class BigFactorial {
    // Little-endian base-10000 digits.
    static int[] multiply(int[] num, int len, int factor, int[] outLen) {
        int carry = 0;
        for (int i = 0; i < len; i++) {
            int v = num[i] * factor + carry;
            num[i] = v % 10000;
            carry = v / 10000;
        }
        while (carry > 0) {
            num[len++] = carry % 10000;
            carry /= 10000;
        }
        outLen[0] = len;
        return num;
    }

    static String toDecimal(int[] num, int len) {
        StringBuilder sb = new StringBuilder();
        sb.append(num[len - 1]);
        for (int i = len - 2; i >= 0; i--) {
            String part = Integer.toString(num[i]);
            for (int pad = part.length(); pad < 4; pad++) sb.append('0');
            sb.append(part);
        }
        return sb.toString();
    }

    public static void main(String[] args) {
        int[] num = new int[1000];
        num[0] = 1;
        int[] len = {1};
        for (int i = 2; i <= 300; i++) {
            multiply(num, len[0], i, len);
            if (i == 25 || i == 50 || i == 100) System.out.println(i + "! = " + toDecimal(num, len[0]));
        }
        String f300 = toDecimal(num, len[0]);
        int digitSum = 0, zeros = 0;
        for (int i = 0; i < f300.length(); i++) digitSum += f300.charAt(i) - '0';
        for (int i = f300.length() - 1; f300.charAt(i) == '0'; i--) zeros++;
        System.out.println("300! has " + f300.length() + " digits, digit sum " + digitSum + ", trailing zeros " + zeros);
        System.out.println("starts " + f300.substring(0, 30));
    }
}
