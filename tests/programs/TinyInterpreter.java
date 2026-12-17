public class TinyInterpreter {
    // A tiny stack machine: digits push, + - * / % arithmetic, d dup, s swap, p print,
    // r rotate three, [ ... ] loop while top != 0, x pop.
    static long[] stack = new long[256];
    static int sp;
    static StringBuilder out = new StringBuilder();

    static void run(String prog) {
        int pc = 0;
        while (pc < prog.length()) {
            char c = prog.charAt(pc);
            switch (c) {
                case '0': case '1': case '2': case '3': case '4':
                case '5': case '6': case '7': case '8': case '9': {
                    long v = 0;
                    while (pc < prog.length() && Character.isDigit(prog.charAt(pc))) v = v * 10 + (prog.charAt(pc++) - '0');
                    stack[sp++] = v;
                    continue;
                }
                case '+': sp--; stack[sp - 1] += stack[sp]; break;
                case '-': sp--; stack[sp - 1] -= stack[sp]; break;
                case '*': sp--; stack[sp - 1] *= stack[sp]; break;
                case '/': sp--; stack[sp - 1] /= stack[sp]; break;
                case '%': sp--; stack[sp - 1] %= stack[sp]; break;
                case 'd': stack[sp] = stack[sp - 1]; sp++; break;
                case 's': { long t = stack[sp - 1]; stack[sp - 1] = stack[sp - 2]; stack[sp - 2] = t; break; }
                case 'r': {  // rotate: a b c -> b c a
                    long a = stack[sp - 3];
                    stack[sp - 3] = stack[sp - 2];
                    stack[sp - 2] = stack[sp - 1];
                    stack[sp - 1] = a;
                    break;
                }
                case 'x': sp--; break;
                case 'p': out.append(stack[sp - 1]).append(' '); break;
                case '[':
                    if (stack[sp - 1] == 0) {
                        int depth = 1;
                        while (depth > 0) {
                            pc++;
                            if (prog.charAt(pc) == '[') depth++;
                            else if (prog.charAt(pc) == ']') depth--;
                        }
                    }
                    break;
                case ']':
                    if (stack[sp - 1] != 0) {
                        int depth = 1;
                        while (depth > 0) {
                            pc--;
                            if (prog.charAt(pc) == ']') depth++;
                            else if (prog.charAt(pc) == '[') depth--;
                        }
                    }
                    break;
                case ' ': break;
                default: out.append("?").append(c);
            }
            pc++;
        }
    }

    public static void main(String[] args) {
        run("2 3 + p 4 * p 7 % p x");
        System.out.println(out + "sp=" + sp);
        out.setLength(0);
        // countdown from 10
        run("10 [p 1 - ] x");
        System.out.println(out + "sp=" + sp);
        out.setLength(0);
        // factorial of 20 with state (acc, n)
        run("1 20 [d r * s 1 - ] x p");
        System.out.println(out + "sp=" + sp);
    }
}
