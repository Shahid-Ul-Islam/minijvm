package java.lang;

/**
 * Immutable UTF-16 string. minijvm stores the characters in a char[]; the VM
 * creates String objects for literals and reads value directly when printing.
 * Case conversion and character classes cover ASCII and Latin-1 only.
 */
public final class String implements Comparable<String> {
    private final char[] value;
    private int hash;

    public String() {
        this.value = new char[0];
    }

    public String(char[] value) {
        this(value, 0, value.length);
    }

    public String(char[] value, int offset, int count) {
        checkBoundsOffCount(offset, count, value.length);
        char[] v = new char[count];
        System.arraycopy(value, offset, v, 0, count);
        this.value = v;
    }

    public String(String original) {
        this.value = original.value;
        this.hash = original.hash;
    }

    public int length() {
        return value.length;
    }

    public boolean isEmpty() {
        return value.length == 0;
    }

    public char charAt(int index) {
        if (index < 0 || index >= value.length) {
            System.raise("java/lang/StringIndexOutOfBoundsException",
                    "Index " + index + " out of bounds for length " + value.length);
        }
        return value[index];
    }

    public boolean equals(Object anObject) {
        if (this == anObject) return true;
        if (!(anObject instanceof String)) return false;
        String other = (String) anObject;
        int n = value.length;
        if (n != other.value.length) return false;
        for (int i = 0; i < n; i++) {
            if (value[i] != other.value[i]) return false;
        }
        return true;
    }

    public boolean equalsIgnoreCase(String other) {
        if (other == null || other.value.length != value.length) return false;
        for (int i = 0; i < value.length; i++) {
            char a = value[i], b = other.value[i];
            if (a != b && Character.toUpperCase(a) != Character.toUpperCase(b)
                    && Character.toLowerCase(a) != Character.toLowerCase(b)) {
                return false;
            }
        }
        return true;
    }

    public int hashCode() {
        int h = hash;
        if (h == 0) {
            for (int i = 0; i < value.length; i++) h = 31 * h + value[i];
            hash = h;
        }
        return h;
    }

    public int compareTo(String other) {
        int n = Math.min(value.length, other.value.length);
        for (int i = 0; i < n; i++) {
            if (value[i] != other.value[i]) return value[i] - other.value[i];
        }
        return value.length - other.value.length;
    }

    public int indexOf(int ch) {
        return indexOf(ch, 0);
    }

    public int indexOf(int ch, int fromIndex) {
        if (fromIndex < 0) fromIndex = 0;
        for (int i = fromIndex; i < value.length; i++) {
            if (value[i] == ch) return i;
        }
        return -1;
    }

    public int lastIndexOf(int ch) {
        for (int i = value.length - 1; i >= 0; i--) {
            if (value[i] == ch) return i;
        }
        return -1;
    }

    public int indexOf(String str) {
        return indexOf(str, 0);
    }

    public int indexOf(String str, int fromIndex) {
        if (fromIndex < 0) fromIndex = 0;
        int n = value.length, m = str.value.length;
        for (int i = fromIndex; i + m <= n; i++) {
            if (regionMatches(i, str)) return i;
        }
        return -1;
    }

    public int lastIndexOf(String str) {
        for (int i = value.length - str.value.length; i >= 0; i--) {
            if (regionMatches(i, str)) return i;
        }
        return -1;
    }

    private boolean regionMatches(int at, String str) {
        for (int j = 0; j < str.value.length; j++) {
            if (value[at + j] != str.value[j]) return false;
        }
        return true;
    }

    /** The parameter is a CharSequence in the JDK; any String passed in works. */
    public boolean contains(CharSequence s) {
        return indexOf((String) (Object) s) >= 0;
    }

    public boolean startsWith(String prefix) {
        return startsWith(prefix, 0);
    }

    public boolean startsWith(String prefix, int toffset) {
        if (toffset < 0 || toffset > value.length - prefix.value.length) return false;
        return regionMatches(toffset, prefix);
    }

    public boolean endsWith(String suffix) {
        return startsWith(suffix, value.length - suffix.value.length);
    }

    public String substring(int beginIndex) {
        return substring(beginIndex, value.length);
    }

    public String substring(int beginIndex, int endIndex) {
        if (beginIndex < 0 || beginIndex > endIndex || endIndex > value.length) {
            System.raise("java/lang/StringIndexOutOfBoundsException",
                    "begin " + beginIndex + ", end " + endIndex + ", length " + value.length);
        }
        if (beginIndex == 0 && endIndex == value.length) return this;
        return new String(value, beginIndex, endIndex - beginIndex);
    }

    public String concat(String str) {
        if (str.value.length == 0) return this;
        char[] v = new char[value.length + str.value.length];
        System.arraycopy(value, 0, v, 0, value.length);
        System.arraycopy(str.value, 0, v, value.length, str.value.length);
        return new String(v);
    }

    public String replace(char oldChar, char newChar) {
        if (oldChar == newChar) return this;
        char[] v = new char[value.length];
        boolean changed = false;
        for (int i = 0; i < value.length; i++) {
            char c = value[i];
            if (c == oldChar) {
                c = newChar;
                changed = true;
            }
            v[i] = c;
        }
        return changed ? new String(v) : this;
    }

    public String toUpperCase() {
        int extra = 0;
        for (int i = 0; i < value.length; i++) if (value[i] == '\u00df') extra++;
        char[] v = new char[value.length + extra];
        int k = 0;
        for (int i = 0; i < value.length; i++) {
            if (value[i] == '\u00df') {  // sharp s upper-cases to "SS"
                v[k++] = 'S';
                v[k++] = 'S';
            } else {
                v[k++] = Character.toUpperCase(value[i]);
            }
        }
        return new String(v);
    }

    public String toLowerCase() {
        char[] v = new char[value.length];
        for (int i = 0; i < v.length; i++) v[i] = Character.toLowerCase(value[i]);
        return new String(v);
    }

    public String trim() {
        int begin = 0, end = value.length;
        while (begin < end && value[begin] <= ' ') begin++;
        while (end > begin && value[end - 1] <= ' ') end--;
        return substring(begin, end);
    }

    public boolean isBlank() {
        for (int i = 0; i < value.length; i++) {
            if (!Character.isWhitespace(value[i])) return false;
        }
        return true;
    }

    public String repeat(int count) {
        if (count < 0) System.raise("java/lang/IllegalArgumentException", "count is negative: " + count);
        char[] v = new char[value.length * count];
        for (int i = 0; i < count; i++) System.arraycopy(value, 0, v, i * value.length, value.length);
        return new String(v);
    }

    public char[] toCharArray() {
        char[] v = new char[value.length];
        System.arraycopy(value, 0, v, 0, value.length);
        return v;
    }

    public String toString() {
        return this;
    }

    public native String intern();

    public static String valueOf(Object obj) {
        return obj == null ? "null" : obj.toString();
    }

    public static String valueOf(char[] data) {
        return new String(data);
    }

    public static String valueOf(char[] data, int offset, int count) {
        return new String(data, offset, count);
    }

    public static String copyValueOf(char[] data) {
        return new String(data);
    }

    public static String valueOf(boolean b) {
        return b ? "true" : "false";
    }

    public static String valueOf(char c) {
        char[] v = new char[1];
        v[0] = c;
        return new String(v);
    }

    public static String valueOf(int i) {
        return Integer.toString(i);
    }

    public static String valueOf(long l) {
        return Long.toString(l);
    }

    static void checkBoundsOffCount(int offset, int count, int length) {
        if (offset < 0 || count < 0 || offset > length - count) {
            System.raise("java/lang/StringIndexOutOfBoundsException",
                    "offset " + offset + ", count " + count + ", length " + length);
        }
    }
}
