package java.lang;

/** Growable character buffer. javac -XDstringConcat=inline compiles + to calls on this class. */
public final class StringBuilder {
    private char[] value;
    private int count;

    public StringBuilder() {
        value = new char[16];
    }

    public StringBuilder(int capacity) {
        if (capacity < 0) System.raise("java/lang/NegativeArraySizeException", "" + capacity);
        value = new char[capacity];
    }

    public StringBuilder(String str) {
        value = new char[str.length() + 16];
        append(str);
    }

    public int length() {
        return count;
    }

    public char charAt(int index) {
        checkIndex(index, count);
        return value[index];
    }

    public void setCharAt(int index, char ch) {
        checkIndex(index, count);
        value[index] = ch;
    }

    public void setLength(int newLength) {
        if (newLength < 0) System.raise("java/lang/StringIndexOutOfBoundsException", "String index out of range: " + newLength);
        ensureCapacity(newLength);
        for (int i = count; i < newLength; i++) value[i] = 0;
        count = newLength;
    }

    private void ensureCapacity(int minimum) {
        if (minimum > value.length) {
            int n = value.length * 2 + 2;
            if (n < minimum) n = minimum;
            char[] v = new char[n];
            System.arraycopy(value, 0, v, 0, count);
            value = v;
        }
    }

    public StringBuilder append(String str) {
        if (str == null) str = "null";
        int n = str.length();
        ensureCapacity(count + n);
        for (int i = 0; i < n; i++) value[count + i] = str.charAt(i);
        count += n;
        return this;
    }

    public StringBuilder append(char c) {
        ensureCapacity(count + 1);
        value[count++] = c;
        return this;
    }

    public StringBuilder append(char[] str) {
        ensureCapacity(count + str.length);
        System.arraycopy(str, 0, value, count, str.length);
        count += str.length;
        return this;
    }

    public StringBuilder append(int i) {
        return append(Integer.toString(i));
    }

    public StringBuilder append(long l) {
        return append(Long.toString(l));
    }

    public StringBuilder append(boolean b) {
        return append(b ? "true" : "false");
    }

    public StringBuilder append(Object obj) {
        return append(String.valueOf(obj));
    }

    /** The JDK's parameter type; any object passed in is appended via toString. */
    public StringBuilder append(CharSequence s) {
        return append(String.valueOf((Object) s));
    }

    public StringBuilder insert(int offset, String str) {
        if (offset < 0 || offset > count) System.raise("java/lang/StringIndexOutOfBoundsException", "offset " + offset + ", length " + count);
        if (str == null) str = "null";
        int n = str.length();
        ensureCapacity(count + n);
        System.arraycopy(value, offset, value, offset + n, count - offset);
        for (int i = 0; i < n; i++) value[offset + i] = str.charAt(i);
        count += n;
        return this;
    }

    public StringBuilder insert(int offset, char c) {
        return insert(offset, String.valueOf(c));
    }

    public StringBuilder insert(int offset, int i) {
        return insert(offset, Integer.toString(i));
    }

    public StringBuilder insert(int offset, long l) {
        return insert(offset, Long.toString(l));
    }

    public StringBuilder deleteCharAt(int index) {
        checkIndex(index, count);
        System.arraycopy(value, index + 1, value, index, count - index - 1);
        count--;
        return this;
    }

    public StringBuilder delete(int start, int end) {
        if (end > count) end = count;
        if (start < 0 || start > end) {
            System.raise("java/lang/StringIndexOutOfBoundsException", "start " + start + ", end " + end + ", length " + count);
        }
        System.arraycopy(value, end, value, start, count - end);
        count -= end - start;
        return this;
    }

    public StringBuilder reverse() {
        for (int i = 0, j = count - 1; i < j; i++, j--) {
            char t = value[i];
            value[i] = value[j];
            value[j] = t;
        }
        return this;
    }

    public int indexOf(String str) {
        return toString().indexOf(str);
    }

    public String substring(int start) {
        return toString().substring(start);
    }

    public String substring(int start, int end) {
        return toString().substring(start, end);
    }

    public String toString() {
        return new String(value, 0, count);
    }

    private static void checkIndex(int index, int length) {
        if (index < 0 || index >= length) {
            System.raise("java/lang/StringIndexOutOfBoundsException", "index " + index + ",length " + length);
        }
    }
}
