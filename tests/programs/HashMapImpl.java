public class HashMapImpl {
    static class Entry {
        final String key;
        int value;
        Entry next;
        Entry(String key, int value, Entry next) { this.key = key; this.value = value; this.next = next; }
    }

    Entry[] table = new Entry[8];
    int size;

    int index(String key, int length) { return (key.hashCode() & 0x7fffffff) % length; }

    void put(String key, int value) {
        int i = index(key, table.length);
        for (Entry e = table[i]; e != null; e = e.next) {
            if (e.key.equals(key)) { e.value = value; return; }
        }
        table[i] = new Entry(key, value, table[i]);
        if (++size > table.length * 3 / 4) resize();
    }

    Integer get(String key) {
        for (Entry e = table[index(key, table.length)]; e != null; e = e.next) {
            if (e.key.equals(key)) return e.value;
        }
        return null;
    }

    void resize() {
        Entry[] old = table;
        table = new Entry[old.length * 2];
        for (Entry head : old) {
            for (Entry e = head; e != null; ) {
                Entry next = e.next;
                int i = index(e.key, table.length);
                e.next = table[i];
                table[i] = e;
                e = next;
            }
        }
    }

    public static void main(String[] args) {
        HashMapImpl m = new HashMapImpl();
        String text = "the quick brown fox jumps over the lazy dog the fox barks and the dog runs over the hill";
        int start = 0;
        for (int i = 0; i <= text.length(); i++) {
            if (i == text.length() || text.charAt(i) == ' ') {
                String w = text.substring(start, i);
                Integer c = m.get(w);
                m.put(w, c == null ? 1 : c + 1);
                start = i + 1;
            }
        }
        String[] probe = {"the", "fox", "dog", "over", "cat", "hill"};
        for (String p : probe) System.out.println(p + " -> " + m.get(p));
        System.out.println("size " + m.size + " buckets " + m.table.length);
        for (int i = 0; i < 500; i++) m.put("k" + i, i * i);
        long sum = 0;
        for (int i = 0; i < 500; i += 7) sum += m.get("k" + i);
        System.out.println("size " + m.size + " buckets " + m.table.length + " sum " + sum);
        System.out.println("hash codes " + "".hashCode() + " " + "a".hashCode() + " " + "hello world".hashCode() + " "
                + "polygenelubricants".hashCode());
    }
}
