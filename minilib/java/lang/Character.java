package java.lang;

/**
 * Boxed char plus character classification. Classification and case mapping
 * cover ASCII and Latin-1 (U+0000..U+00FF) only: every other character is
 * reported as neither a letter nor a digit and has no case mapping.
 */
public final class Character implements Comparable<Character> {
    public static final char MIN_VALUE = '\u0000';
    public static final char MAX_VALUE = '\uffff';
    public static final int MIN_RADIX = 2;
    public static final int MAX_RADIX = 36;

    private static final Character[] CACHE = new Character[128];

    static {
        for (int i = 0; i < CACHE.length; i++) CACHE[i] = new Character((char) i);
    }

    private final char value;

    @Deprecated
    public Character(char value) {
        this.value = value;
    }

    public static Character valueOf(char c) {
        if (c < 128) return CACHE[c];
        return new Character(c);
    }

    public char charValue() { return value; }

    public int hashCode() { return value; }

    public static int hashCode(char value) { return value; }

    public boolean equals(Object obj) {
        return obj instanceof Character && value == ((Character) obj).value;
    }

    public String toString() { return String.valueOf(value); }

    public static String toString(char c) { return String.valueOf(c); }

    public int compareTo(Character other) { return compare(value, other.value); }

    public static int compare(char x, char y) { return x - y; }

    public static boolean isDigit(char ch) { return ch >= '0' && ch <= '9'; }

    public static boolean isLetter(char ch) {
        if (ch < 128) return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
        return ch == '\u00aa' || ch == '\u00b5' || ch == '\u00ba'
                || (ch >= '\u00c0' && ch <= '\u00ff' && ch != '\u00d7' && ch != '\u00f7');
    }

    public static boolean isLetterOrDigit(char ch) { return isLetter(ch) || isDigit(ch); }

    public static boolean isAlphabetic(int codePoint) {
        return codePoint >= 0 && codePoint <= 0xff && isLetter((char) codePoint);
    }

    public static boolean isUpperCase(char ch) {
        return (ch >= 'A' && ch <= 'Z') || (ch >= '\u00c0' && ch <= '\u00de' && ch != '\u00d7');
    }

    public static boolean isLowerCase(char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= '\u00df' && ch <= '\u00ff' && ch != '\u00f7')
                || ch == '\u00aa' || ch == '\u00b5' || ch == '\u00ba';
    }

    public static boolean isWhitespace(char ch) {
        return ch == ' ' || (ch >= '\t' && ch <= '\r') || (ch >= '\u001c' && ch <= '\u001f');
    }

    public static boolean isSpaceChar(char ch) { return ch == ' ' || ch == '\u00a0'; }

    public static char toUpperCase(char ch) {
        if (ch >= 'a' && ch <= 'z') return (char) (ch - 32);
        if (ch >= '\u00e0' && ch <= '\u00fe' && ch != '\u00f7') return (char) (ch - 32);
        if (ch == '\u00b5') return '\u039c';
        if (ch == '\u00ff') return '\u0178';
        return ch;
    }

    public static char toLowerCase(char ch) {
        if (ch >= 'A' && ch <= 'Z') return (char) (ch + 32);
        if (ch >= '\u00c0' && ch <= '\u00de' && ch != '\u00d7') return (char) (ch + 32);
        return ch;
    }

    public static int digit(char ch, int radix) {
        if (radix < MIN_RADIX || radix > MAX_RADIX) return -1;
        int d;
        if (ch >= '0' && ch <= '9') d = ch - '0';
        else if (ch >= 'a' && ch <= 'z') d = ch - 'a' + 10;
        else if (ch >= 'A' && ch <= 'Z') d = ch - 'A' + 10;
        else return -1;
        return d < radix ? d : -1;
    }

    public static int getNumericValue(char ch) {
        if (ch == '\u00b9') return 1;                      // superscript one
        if (ch == '\u00b2' || ch == '\u00b3') return ch - '\u00b0';  // superscript two, three
        if (ch >= '\u00bc' && ch <= '\u00be') return -2;   // vulgar fractions
        return digit(ch, 36);
    }

    public static char forDigit(int digit, int radix) {
        if (digit >= radix || digit < 0 || radix < MIN_RADIX || radix > MAX_RADIX) return '\0';
        if (digit < 10) return (char) ('0' + digit);
        return (char) ('a' - 10 + digit);
    }
}
