package java.lang;

/** Root of the class hierarchy. minijvm's version keeps only what v1 needs. */
public class Object {
    public Object() {}

    /** Identity hash code, assigned by the VM on first use. */
    public native int hashCode();

    public boolean equals(Object obj) {
        return this == obj;
    }

    /** Shallow copy. The VM supports arrays and classes that implement Cloneable. */
    protected native Object clone() throws CloneNotSupportedException;

    public String toString() {
        return className(this) + "@" + Integer.toHexString(hashCode());
    }

    /** Binary name of the object's class, e.g. "java.lang.String". */
    static native String className(Object o);
}
