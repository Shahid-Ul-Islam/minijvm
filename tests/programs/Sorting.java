public class Sorting {
    static int seed = 12345;

    static int next() {
        seed = seed * 1103515245 + 12345;
        return (seed >>> 8) % 1000 - 500;
    }

    static int[] data(int n) {
        int[] a = new int[n];
        for (int i = 0; i < n; i++) a[i] = next();
        return a;
    }

    static void bubble(int[] a) {
        for (int i = 0; i < a.length; i++)
            for (int j = 0; j + 1 < a.length - i; j++)
                if (a[j] > a[j + 1]) { int t = a[j]; a[j] = a[j + 1]; a[j + 1] = t; }
    }

    static void insertion(int[] a) {
        for (int i = 1; i < a.length; i++) {
            int v = a[i], j = i - 1;
            while (j >= 0 && a[j] > v) { a[j + 1] = a[j]; j--; }
            a[j + 1] = v;
        }
    }

    static void selection(int[] a) {
        for (int i = 0; i < a.length; i++) {
            int m = i;
            for (int j = i + 1; j < a.length; j++) if (a[j] < a[m]) m = j;
            int t = a[i]; a[i] = a[m]; a[m] = t;
        }
    }

    static void merge(int[] a, int[] tmp, int lo, int hi) {
        if (hi - lo < 2) return;
        int mid = (lo + hi) >>> 1;
        merge(a, tmp, lo, mid);
        merge(a, tmp, mid, hi);
        int i = lo, j = mid, k = lo;
        while (i < mid && j < hi) tmp[k++] = a[i] <= a[j] ? a[i++] : a[j++];
        while (i < mid) tmp[k++] = a[i++];
        while (j < hi) tmp[k++] = a[j++];
        System.arraycopy(tmp, lo, a, lo, hi - lo);
    }

    static void quick(int[] a, int lo, int hi) {
        if (lo >= hi) return;
        int p = a[(lo + hi) >>> 1], i = lo, j = hi;
        while (i <= j) {
            while (a[i] < p) i++;
            while (a[j] > p) j--;
            if (i <= j) { int t = a[i]; a[i] = a[j]; a[j] = t; i++; j--; }
        }
        quick(a, lo, j);
        quick(a, i, hi);
    }

    static void sift(int[] a, int i, int n) {
        while (true) {
            int l = 2 * i + 1, r = l + 1, m = i;
            if (l < n && a[l] > a[m]) m = l;
            if (r < n && a[r] > a[m]) m = r;
            if (m == i) return;
            int t = a[i]; a[i] = a[m]; a[m] = t;
            i = m;
        }
    }

    static void heap(int[] a) {
        for (int i = a.length / 2 - 1; i >= 0; i--) sift(a, i, a.length);
        for (int n = a.length - 1; n > 0; n--) {
            int t = a[0]; a[0] = a[n]; a[n] = t;
            sift(a, 0, n);
        }
    }

    static void counting(int[] a) {
        int[] counts = new int[1000];
        for (int v : a) counts[v + 500]++;
        int k = 0;
        for (int v = 0; v < 1000; v++) while (counts[v]-- > 0) a[k++] = v - 500;
    }

    static String describe(int[] a) {
        long h = 0;
        boolean sorted = true;
        for (int i = 0; i < a.length; i++) {
            h = h * 1000003 + a[i];
            if (i > 0 && a[i - 1] > a[i]) sorted = false;
        }
        return "sorted=" + sorted + " first=" + a[0] + " last=" + a[a.length - 1] + " hash=" + h;
    }

    public static void main(String[] args) {
        String[] names = {"bubble", "insertion", "selection", "merge", "quick", "heap", "counting"};
        for (int s = 0; s < names.length; s++) {
            seed = 777;
            int[] a = data(300);
            switch (s) {
                case 0: bubble(a); break;
                case 1: insertion(a); break;
                case 2: selection(a); break;
                case 3: merge(a, new int[a.length], 0, a.length); break;
                case 4: quick(a, 0, a.length - 1); break;
                case 5: heap(a); break;
                default: counting(a); break;
            }
            System.out.println(names[s] + ": " + describe(a));
        }
        int[] small = {5, -2, 9, 0, 3};
        insertion(small);
        for (int v : small) System.out.print(v + " ");
        System.out.println();
    }
}
