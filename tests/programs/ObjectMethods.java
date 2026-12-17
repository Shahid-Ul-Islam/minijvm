public class ObjectMethods {
    static class Money {
        final long cents;
        final String currency;
        Money(long cents, String currency) { this.cents = cents; this.currency = currency; }

        public boolean equals(Object o) {
            if (this == o) return true;
            if (!(o instanceof Money)) return false;
            Money m = (Money) o;
            return cents == m.cents && currency.equals(m.currency);
        }

        public int hashCode() { return 31 * Long.hashCode(cents) + currency.hashCode(); }

        public String toString() {
            long abs = Math.abs(cents);
            String frac = abs % 100 < 10 ? "0" + abs % 100 : "" + abs % 100;
            return (cents < 0 ? "-" : "") + abs / 100 + "." + frac + " " + currency;
        }
    }

    static class Silent {}

    public static void main(String[] args) {
        Money a = new Money(12345, "EUR"), b = new Money(12345, "EUR"), c = new Money(-5, "USD");
        System.out.println(a + " | " + c + " | " + new Money(100, "GBP"));
        System.out.println(a.equals(b) + " " + (a == b) + " " + a.equals(c) + " " + a.equals("x") + " " + a.equals(null));
        System.out.println((a.hashCode() == b.hashCode()) + " " + a.hashCode());
        Object o = a;
        System.out.println(o.toString() + " " + o.equals(b) + " " + String.valueOf(o));
        System.out.println(a);
        Object plain = new Silent();
        System.out.println(plain.equals(plain) + " " + plain.equals(new Silent()) + " " + (plain.hashCode() == plain.hashCode())
                + " " + (System.identityHashCode(plain) == plain.hashCode()) + " " + System.identityHashCode(null));
        String text = plain.toString();
        System.out.println(text.startsWith("ObjectMethods$Silent@") + " " + (text.length() > 21));
        Object[] mixed = {a, "str", 42, 'c', 7L, null};
        StringBuilder sb = new StringBuilder();
        for (Object m : mixed) sb.append(m).append(';');
        System.out.println(sb);
    }
}
