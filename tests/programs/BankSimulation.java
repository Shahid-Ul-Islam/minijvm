public class BankSimulation {
    abstract static class Account {
        private static int nextNumber = 1000;
        final int number;
        final String owner;
        protected long balance;
        int transactions;

        Account(String owner, long initial) {
            this.number = nextNumber++;
            this.owner = owner;
            this.balance = initial;
        }

        boolean withdraw(long amount) {
            if (amount <= 0 || amount > available()) return false;
            balance -= amount;
            transactions++;
            return true;
        }

        void deposit(long amount) {
            balance += amount;
            transactions++;
        }

        long available() { return balance; }
        abstract void monthEnd();
        abstract String type();

        public String toString() { return type() + "#" + number + "(" + owner + ", " + balance + ", tx=" + transactions + ")"; }
    }

    static class Checking extends Account {
        final long overdraft;
        Checking(String owner, long initial, long overdraft) { super(owner, initial); this.overdraft = overdraft; }
        long available() { return balance + overdraft; }
        void monthEnd() { if (balance < 0) balance -= 15; }
        String type() { return "Checking"; }
    }

    static class Savings extends Account {
        final int rateBasisPoints;
        Savings(String owner, long initial, int rate) { super(owner, initial); this.rateBasisPoints = rate; }
        void monthEnd() { balance += balance * rateBasisPoints / 10000; }
        String type() { return "Savings"; }
    }

    static boolean transfer(Account from, Account to, long amount) {
        if (!from.withdraw(amount)) return false;
        to.deposit(amount);
        return true;
    }

    public static void main(String[] args) {
        Account[] accounts = {new Checking("ann", 500, 200), new Savings("bob", 10000, 125), new Checking("cy", 0, 0),
                new Savings("dee", 250, 300)};
        long seed = 99;
        int ok = 0, failed = 0;
        for (int month = 1; month <= 12; month++) {
            for (int t = 0; t < 25; t++) {
                seed = (seed * 25214903917L + 11) & ((1L << 48) - 1);
                int from = (int) ((seed >>> 17) % accounts.length);
                int to = (int) ((seed >>> 29) % accounts.length);
                long amount = (seed >>> 40) % 700;
                if (from != to && transfer(accounts[from], accounts[to], amount)) ok++; else failed++;
            }
            for (Account a : accounts) a.monthEnd();
            if (month % 4 == 0) {
                System.out.println("month " + month);
                for (Account a : accounts) System.out.println("  " + a);
            }
        }
        long total = 0;
        for (Account a : accounts) total += a.balance;
        System.out.println("transfers ok=" + ok + " failed=" + failed + " total=" + total);
    }
}
