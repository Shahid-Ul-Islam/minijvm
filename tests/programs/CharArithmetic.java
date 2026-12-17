public class CharArithmetic {
    static String caesar(String s, int shift) {
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            if (Character.isUpperCase(c)) c = (char) ('A' + (c - 'A' + shift + 26) % 26);
            else if (Character.isLowerCase(c)) c = (char) ('a' + (c - 'a' + shift + 26) % 26);
            sb.append(c);
        }
        return sb.toString();
    }

    public static void main(String[] args) {
        char c = 'x';
        c++;
        c += 1;
        System.out.println(c + " " + (int) c + " " + (char) (c + 1) + " " + (c + 1));
        char wrap = 0;
        wrap--;
        System.out.println((int) wrap + " " + (int) Character.MAX_VALUE + " " + (int) (char) -1 + " " + (int) (char) 65601);
        char[] alphabet = new char[26];
        for (int i = 0; i < 26; i++) alphabet[i] = (char) ('a' + i);
        System.out.println(new String(alphabet));
        System.out.println(caesar("Hello, World! xyz", 3) + " | " + caesar(caesar("Round Trip", 11), -11));
        String mixed = "a1B2 c3_D!";
        StringBuilder kinds = new StringBuilder();
        for (int i = 0; i < mixed.length(); i++) {
            char ch = mixed.charAt(i);
            kinds.append(Character.isDigit(ch) ? 'd' : Character.isLetter(ch) ? (Character.isUpperCase(ch) ? 'U' : 'l')
                    : Character.isWhitespace(ch) ? 's' : '?');
        }
        System.out.println(kinds + " " + Character.isLetterOrDigit('_') + " " + Character.toUpperCase('q') + Character.toLowerCase('Q'));
        System.out.println(Character.digit('7', 10) + " " + Character.digit('f', 16) + " " + Character.digit('z', 10) + " "
                + Character.forDigit(11, 16) + " " + Character.getNumericValue('Z'));
        int sum = 0;
        for (char ch = 'a'; ch <= 'z'; ch++) sum += ch;
        System.out.println("sum " + sum);
        short s = (short) 'A';
        byte b = (byte) 'ÿ';
        char fromByte = (char) b;
        System.out.println(s + " " + b + " " + (int) fromByte);
        Character boxed = 'k';
        char unboxed = boxed;
        System.out.println(boxed + " " + (unboxed + 1) + " " + boxed.equals('k') + " " + Character.valueOf('k').hashCode()
                + " " + Character.compare('a', 'z'));
    }
}
