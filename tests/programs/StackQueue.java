public class StackQueue {
    static class IntStack {
        private int[] items = new int[2];
        private int size;

        void push(int v) {
            if (size == items.length) {
                int[] bigger = new int[items.length * 2];
                System.arraycopy(items, 0, bigger, 0, size);
                items = bigger;
            }
            items[size++] = v;
        }

        int pop() { return items[--size]; }
        int peek() { return items[size - 1]; }
        boolean isEmpty() { return size == 0; }
    }

    static class RingQueue {
        private final long[] items;
        private int head, tail, count;

        RingQueue(int capacity) { items = new long[capacity]; }

        boolean offer(long v) {
            if (count == items.length) return false;
            items[tail] = v;
            tail = (tail + 1) % items.length;
            count++;
            return true;
        }

        long poll() {
            long v = items[head];
            head = (head + 1) % items.length;
            count--;
            return v;
        }
    }

    static int evalRpn(String expr) {
        IntStack s = new IntStack();
        int i = 0;
        while (i < expr.length()) {
            char c = expr.charAt(i);
            if (c == ' ') { i++; continue; }
            if (Character.isDigit(c)) {
                int v = 0;
                while (i < expr.length() && Character.isDigit(expr.charAt(i))) v = v * 10 + (expr.charAt(i++) - '0');
                s.push(v);
                continue;
            }
            int b = s.pop(), a = s.pop();
            switch (c) {
                case '+': s.push(a + b); break;
                case '-': s.push(a - b); break;
                case '*': s.push(a * b); break;
                case '/': s.push(a / b); break;
                default: throw new IllegalStateException();
            }
            i++;
        }
        return s.pop();
    }

    static boolean balanced(String s) {
        IntStack st = new IntStack();
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            if (c == '(' || c == '[' || c == '{') st.push(c);
            else if (c == ')' || c == ']' || c == '}') {
                if (st.isEmpty()) return false;
                char o = (char) st.pop();
                if ((c == ')' && o != '(') || (c == ']' && o != '[') || (c == '}' && o != '{')) return false;
            }
        }
        return st.isEmpty();
    }

    public static void main(String[] args) {
        IntStack s = new IntStack();
        for (int i = 0; i < 20; i++) s.push(i * 3);
        System.out.print("pop:");
        while (!s.isEmpty()) System.out.print(" " + s.pop());
        System.out.println();
        System.out.println("rpn " + evalRpn("3 4 + 2 *") + " " + evalRpn("100 7 / 3 -") + " " + evalRpn("5 1 2 + 4 * + 3 -"));
        String[] tests = {"([]{})", "([)]", "((", "", "{[()()]}"};
        for (String t : tests) System.out.println("'" + t + "' balanced: " + balanced(t));
        RingQueue q = new RingQueue(4);
        for (long v = 1; v <= 6; v++) System.out.print(q.offer(v * v) + " ");
        System.out.println();
        System.out.println(q.poll() + " " + q.poll());
        q.offer(100);
        q.offer(200);
        while (q.count > 0) System.out.print(q.poll() + " ");
        System.out.println();
    }
}
