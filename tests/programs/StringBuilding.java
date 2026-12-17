public class StringBuilding {
    public static void main(String[] args) {
        StringBuilder sb = new StringBuilder();
        sb.append("abc").append(123).append('x').append(true).append(-9876543210L).append((Object) null).append((String) null);
        System.out.println(sb + " len=" + sb.length());
        sb.insert(0, "<<").insert(sb.length(), ">>").insert(5, 7).insert(3, '-');
        System.out.println(sb);
        sb.reverse();
        System.out.println(sb);
        sb.setCharAt(0, '#');
        sb.deleteCharAt(1);
        sb.delete(2, 6);
        System.out.println(sb + " " + sb.charAt(3) + " " + sb.indexOf("eslaf"));
        sb.setLength(4);
        System.out.println("[" + sb + "]");

        String s = "";
        for (int i = 0; i < 10; i++) s += i % 3 == 0 ? "fizz" : String.valueOf(i);
        System.out.println(s);

        StringBuilder big = new StringBuilder(2);
        for (int i = 0; i < 1000; i++) big.append((char) ('a' + i % 26));
        System.out.println(big.length() + " " + big.substring(990) + " " + big.toString().hashCode());

        char c = 'A';
        c += 2;
        int code = 'A' + 2;
        System.out.println("" + c + code + (char) code + 'B' + 1 + 2 + (1 + 2));
        String n = null;
        Object o = new StringBuilder("sb-as-object");
        System.out.println("null: " + n + ", object: " + o + ", chars: " + new char[] {'h', 'i'}.length);
        char[] hello = {'h', 'e', 'l', 'l', 'o'};
        System.out.println(hello);
        System.out.println(String.valueOf(hello, 1, 3));
    }
}
