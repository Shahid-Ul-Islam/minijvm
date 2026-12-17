// minilib's Character covers ASCII and Latin-1 exactly; this checks every
// method it implements against the JDK for all 256 Latin-1 characters.
public class CharacterLatin1 {
    public static void main(String[] args) {
        for (int i = 0; i < 256; i++) {
            char c = (char) i;
            StringBuilder sb = new StringBuilder();
            sb.append(i).append(':');
            sb.append(Character.isLetter(c) ? 'L' : '-');
            sb.append(Character.isDigit(c) ? 'D' : '-');
            sb.append(Character.isLetterOrDigit(c) ? 'A' : '-');
            sb.append(Character.isUpperCase(c) ? 'U' : '-');
            sb.append(Character.isLowerCase(c) ? 'l' : '-');
            sb.append(Character.isWhitespace(c) ? 'W' : '-');
            sb.append(Character.isSpaceChar(c) ? 'S' : '-');
            sb.append(Character.isAlphabetic(i) ? 'a' : '-');
            sb.append(' ').append((int) Character.toUpperCase(c));
            sb.append(' ').append((int) Character.toLowerCase(c));
            sb.append(' ').append(Character.digit(c, 36));
            sb.append(' ').append(Character.getNumericValue(c));
            String s = String.valueOf(c);
            sb.append(' ').append(s.toUpperCase().length()).append(' ').append(s.trim().length());
            System.out.println(sb);
        }
    }
}
