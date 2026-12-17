public class Strings {
    public static void main(String[] args) {
        String s = "Hello, Mini JVM!";
        System.out.println(s.length() + " " + s.charAt(7) + " " + s.indexOf('M') + " " + s.indexOf("JVM") + " " + s.indexOf('z')
                + " " + s.lastIndexOf('l') + " " + s.indexOf('l', 4) + " " + s.lastIndexOf("i"));
        System.out.println(s.substring(7) + "|" + s.substring(0, 5) + "|" + s.substring(16) + "|" + s.substring(3, 3) + "|");
        System.out.println(s.toUpperCase() + " " + s.toLowerCase());
        System.out.println(s.startsWith("Hell") + " " + s.startsWith("JVM", 12) + " " + s.endsWith("!") + " " + s.contains("Mini")
                + " " + s.contains("mini"));
        System.out.println("  padded \t".trim() + "|" + "   ".trim() + "|" + "x".repeat(5) + "|" + "ab".repeat(0) + "|");
        System.out.println("banana".replace('a', 'o') + " " + "a-b-c".replace('-', '+') + " " + "abc".concat("def") + " " + "".isEmpty()
                + " " + " ".isBlank());
        String a = "hello", b = "hel" + "lo", c = new String("hello"), d = c.intern();
        String e = new StringBuilder("hel").append("lo").toString();
        System.out.println((a == b) + " " + (a == c) + " " + a.equals(c) + " " + (a == d) + " " + (a == e) + " " + a.equals(e)
                + " " + (e.intern() == a));
        System.out.println("apple".compareTo("banana") + " " + "b".compareTo("a") + " " + "abc".compareTo("abcd") + " "
                + "same".compareTo("same") + " " + "Zebra".compareTo("apple"));
        System.out.println("HeLLo".equalsIgnoreCase("hello") + " " + "abc".equals(null) + " " + "abc".equals("abd"));
        char[] chars = "reverse me".toCharArray();
        for (int i = 0, j = chars.length - 1; i < j; i++, j--) { char t = chars[i]; chars[i] = chars[j]; chars[j] = t; }
        System.out.println(new String(chars) + " " + String.valueOf(chars).length());
        String csv = "alpha,beta,,gamma,delta";
        int start = 0, count = 0;
        StringBuilder out = new StringBuilder();
        while (true) {
            int comma = csv.indexOf(',', start);
            String field = comma < 0 ? csv.substring(start) : csv.substring(start, comma);
            out.append('[').append(field).append(']');
            count++;
            if (comma < 0) break;
            start = comma + 1;
        }
        System.out.println(count + " " + out);
        System.out.println(String.valueOf(12) + String.valueOf(-3L) + String.valueOf('c') + String.valueOf(false)
                + String.valueOf((Object) null));
        int vowels = 0;
        String text = "The quick brown fox jumps over the lazy dog";
        for (int i = 0; i < text.length(); i++) {
            switch (Character.toLowerCase(text.charAt(i))) {
                case 'a': case 'e': case 'i': case 'o': case 'u': vowels++;
            }
        }
        System.out.println("vowels " + vowels + " hash " + text.hashCode());
        String text2 = """
            Text block line one
              indented line
            end""";
        System.out.println(text2);
    }
}
