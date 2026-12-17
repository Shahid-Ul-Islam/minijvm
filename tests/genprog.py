#!/usr/bin/env python3
"""Random Java program generator for differential testing of minijvm.

Every program it writes compiles with javac --release 21, terminates, and
stays inside minijvm's v1 scope: int, long, boolean, byte, short and char
arithmetic, Strings and StringBuilder, arrays (including 2D and object
arrays), classes with inheritance, overriding and super calls, a plain
interface, static initialisers, switches, loops and bounded recursion. No
floating point, no exception handling, no lambdas.

Expressions are generated per Java type, so they always type-check.
Divisors are forced non-zero, array indices are reduced into range, loops
have constant bounds and calls only go to methods defined earlier (plus one
recursive method with a bounded depth), so programs always terminate. A few
programs deliberately end with an uncaught exception or System.exit to
exercise exit codes.

    tests/genprog.py --seed 1 --count 300 --out /tmp/gen
    tests/difftest.py /tmp/gen

Standard library only.
"""

import argparse
import random
from pathlib import Path

INT, LONG, BYTE, SHORT, CHAR, BOOL, STR = "int", "long", "byte", "short", "char", "boolean", "String"
INTLIKE = (INT, BYTE, SHORT, CHAR)          # promote to int in arithmetic
PRIMS = (INT, LONG, BYTE, SHORT, CHAR, BOOL)
WORDS = ["alpha", "beta", "gamma", "delta", "x", "yy", "Zed", "mini", "JVM", "a b", "0", "42", "abc", "Hello"]
INT_LITS = [0, 1, -1, 2, 3, 7, 10, 31, 100, 127, 128, -128, 255, 1000, 32767, -32768, 65535, 65536, 1 << 20,
            2147483647, -2147483648, 123456789, -987654321]
LONG_LITS = [0, 1, -1, 2, 1000, 4294967296, -4294967296, 9223372036854775807, -9223372036854775808,
             6364136223846793005, 1442695040888963407, 1 << 40, 99999999999]


class Var:
    def __init__(self, name, type_, mutable=True):
        self.name, self.type, self.mutable = name, type_, mutable


class ClassInfo:
    def __init__(self, name, parent):
        self.name, self.parent = name, parent
        self.fields = []        # (name, type) declared here
        self.implements = False  # implements Shape directly
        self.children = []


class Gen:
    def __init__(self, rng, class_name):
        self.r = rng
        self.cls = class_name
        self.lines = []
        self.indent = 0
        self.counter = 0
        self.scopes = [[]]
        self.methods = []        # (name, return type, param types) callable from current context
        self.classes = []
        self.in_class = None     # ClassInfo while generating a class body
        self.budget = 0
        self.loop_depth = 0
        self.call_loop_limit = 1

    # ---------------------------------------------------------------- output
    def emit(self, line):
        self.lines.append("    " * self.indent + line)

    def fresh(self, prefix):
        self.counter += 1
        return f"{prefix}{self.counter}"

    def chance(self, p):
        return self.r.random() < p

    # ---------------------------------------------------------------- scopes
    def push(self):
        self.scopes.append([])

    def pop(self):
        self.scopes.pop()

    def declare(self, name, type_, mutable=True):
        self.scopes[-1].append(Var(name, type_, mutable))

    def vars(self, types, mutable=False):
        out = []
        for scope in self.scopes:
            for v in scope:
                if v.type in types and (v.mutable or not mutable):
                    out.append(v)
        return out

    def var_of(self, types, mutable=False):
        vs = self.vars(types, mutable)
        return self.r.choice(vs) if vs else None

    def objects(self):
        return [v for scope in self.scopes for v in scope if isinstance(v.type, ClassInfo)]

    def shapes(self):
        return [v for scope in self.scopes for v in scope if v.type == "Shape"]

    def arrays(self, elem):
        return [v for scope in self.scopes for v in scope if v.type == elem + "[]"]

    # ---------------------------------------------------------------- literals
    def int_lit(self):
        v = self.r.choice(INT_LITS) if self.chance(0.6) else self.r.randint(-5000, 5000)
        return f"({v})" if v < 0 else str(v)

    def long_lit(self):
        v = self.r.choice(LONG_LITS) if self.chance(0.6) else self.r.randint(-10 ** 12, 10 ** 12)
        if v == -9223372036854775808:
            return "Long.MIN_VALUE"
        return f"({v}L)" if v < 0 else f"{v}L"

    def char_lit(self):
        return "'" + self.r.choice("abcdefgxyzABCXYZ0123456789 +-*_#") + "'"

    def str_lit(self):
        return '"' + self.r.choice(WORDS) + '"'

    # ---------------------------------------------------------------- expressions
    def expr(self, t, d):
        if t == INT:
            return self.int_expr(d)
        if t == LONG:
            return self.long_expr(d)
        if t == BOOL:
            return self.bool_expr(d)
        if t == STR:
            return self.str_expr(d)
        return self.narrow_expr(t, d)

    def leaf(self, t):
        if t == INT:
            v = self.var_of(INTLIKE)
            return v.name if v and self.chance(0.6) else self.int_lit()
        if t == LONG:
            v = self.var_of((LONG,) + INTLIKE)
            return v.name if v and self.chance(0.6) else self.long_lit()
        if t == BOOL:
            v = self.var_of((BOOL,))
            return v.name if v and self.chance(0.6) else self.r.choice(["true", "false"])
        if t == STR:
            v = self.var_of((STR,))
            return v.name if v and self.chance(0.5) else self.str_lit()
        v = self.var_of((t,))
        if v and self.chance(0.6):
            return v.name
        if t == CHAR:
            return self.char_lit()
        return f"(({t}) {self.int_lit()})"

    def call_method(self, ret, d):
        # Calls inside loops multiply work, so they are limited to shallow
        # loops: generated programs must stay fast in an interpreter.
        if self.loop_depth > self.call_loop_limit:
            return None
        cands = [m for m in self.methods if m[1] == ret]
        if not cands:
            return None
        name, _, params = self.r.choice(cands)
        if name == "rec":
            return f"rec(idx({self.int_expr(d - 1)}, 16), {self.int_expr(d - 1)})"
        args = ", ".join(self.expr(p, d - 1) for p in params)
        return f"{name}({args})"

    def int_expr(self, d):
        if d <= 0 or self.chance(0.2):
            return self.leaf(INT)
        k = self.r.randrange(20)
        a = lambda: self.int_expr(d - 1)
        if k <= 3:
            op = self.r.choice(["+", "-", "*", "+", "-", "*", "&", "|", "^"])
            return f"({a()} {op} {a()})"
        if k == 4:
            return f"({a()} {self.r.choice(['<<', '>>', '>>>'])} {a()})"
        if k == 5:
            op = self.r.choice(["/", "%"])
            if self.chance(0.5):
                return f"({a()} {op} ({a()} | 1))"
            return f"{'div' if op == '/' else 'rem'}({a()}, {a()})"
        if k == 6:
            return f"({self.r.choice(['-', '~'])}{a()})"
        if k == 7:
            return f"((int) {self.long_expr(d - 1)})"
        if k == 8:
            return f"({self.bool_expr(d - 1)} ? {a()} : {a()})"
        if k == 9:
            c = self.call_method(INT, d)
            if c:
                return c
            return self.leaf(INT)
        if k == 10:
            fn = self.r.choice(["Integer.bitCount({0})", "Math.abs({0})", "Math.max({0}, {1})", "Math.min({0}, {1})",
                                "Math.floorMod({0}, ({1} | 1))", "Math.floorDiv({0}, ({1} | 1))", "Integer.reverse({0})",
                                "Integer.rotateLeft({0}, {1})", "Integer.numberOfLeadingZeros({0})",
                                "Integer.numberOfTrailingZeros({0})", "Integer.signum({0})", "Integer.compare({0}, {1})",
                                "Integer.highestOneBit({0})", "Integer.reverseBytes({0})", "Long.bitCount({2})",
                                "Long.compare({2}, {3})", "Long.numberOfTrailingZeros({2})", "Character.getNumericValue({4})",
                                "Integer.parseInt(Integer.toString({0}))", "Long.hashCode({2})", "Integer.hashCode({0})"])
            return fn.format(a(), a(), self.long_expr(d - 1), self.long_expr(d - 1), self.latin1_char(d - 1))
        if k == 11:
            s = self.str_expr(d - 1)
            fn = self.r.choice(["{0}.length()", "{0}.hashCode()", "{0}.indexOf({2})", "{0}.compareTo({1})",
                                "at({0}, {3})", "{0}.lastIndexOf({2})", "{0}.indexOf({1})"])
            return "(" + fn.format(s, self.str_expr(d - 1), self.narrow_expr(CHAR, d - 1), a()) + ")"
        if k == 12:
            arrs = self.arrays(INT) + self.arrays(BYTE) + self.arrays(SHORT) + self.arrays(CHAR)
            if arrs:
                arr = self.r.choice(arrs)
                if self.chance(0.2):
                    return f"{arr.name}.length"
                return f"{arr.name}[idx({a()}, {arr.name}.length)]"
            grids = self.arrays(INT + "[]")
            if grids:
                g = self.r.choice(grids)
                return f"{g.name}[idx({a()}, {g.name}.length)][idx({a()}, {g.name}[0].length)]"
            return self.leaf(INT)
        if k == 13:
            obj = self.object_int(d)
            return obj if obj else self.leaf(INT)
        if k == 14:
            v = self.var_of((INT,), mutable=True)
            if v:
                form = self.r.choice(["({0} = {1})", "({0} += {1})", "({0}++)", "(++{0})", "({0}--)", "({0} ^= {1})"])
                return form.format(v.name, a())
            return self.leaf(INT)
        if k == 15:
            nv = self.var_of((CHAR, BYTE, SHORT))
            if nv:
                return f"({nv.name} {self.r.choice(['+', '-', '*', '&', '|'])} {a()})"
            return self.leaf(INT)
        return self.leaf(INT)

    def object_int(self, d):
        objs = self.objects()
        shapes = self.shapes()
        if shapes and self.chance(0.3):
            s = self.r.choice(shapes)
            return f"{s.name}.area({self.int_expr(d - 1)})"
        if not objs:
            return None
        o = self.r.choice(objs)
        info = o.type
        choice = self.r.randrange(4)
        if choice == 0:
            return f"{o.name}.calc({self.int_expr(d - 1)})"
        if choice == 1:
            fields = self.visible_fields(info, INT)
            if fields:
                return f"{o.name}.{self.r.choice(fields)}"
        if choice == 2:
            subs = self.subclasses(info)
            if subs:
                sub = self.r.choice(subs)
                fields = [f for f, t in sub.fields if t == INT]
                if fields:
                    return f"({o.name} instanceof {sub.name} ? (({sub.name}) {o.name}).{self.r.choice(fields)} : {self.int_lit()})"
        return f"{o.name}.calc({self.int_expr(d - 1)})"

    def visible_fields(self, info, t):
        out = []
        c = info
        while c:
            out.extend(f for f, ft in c.fields if ft == t)
            c = c.parent
        return out

    def subclasses(self, info):
        out = []
        for c in info.children:
            out.append(c)
            out.extend(self.subclasses(c))
        return out

    def long_expr(self, d):
        if d <= 0 or self.chance(0.2):
            return self.leaf(LONG)
        k = self.r.randrange(12)
        a = lambda: self.long_expr(d - 1)
        if k <= 2:
            op = self.r.choice(["+", "-", "*", "&", "|", "^"])
            return f"({a()} {op} {a()})"
        if k == 3:
            return f"({a()} {self.r.choice(['<<', '>>', '>>>'])} {self.int_expr(d - 1)})"
        if k == 4:
            op = self.r.choice(["/", "%"])
            if self.chance(0.5):
                return f"({a()} {op} ({a()} | 1L))"
            return f"{'ldiv' if op == '/' else 'lrem'}({a()}, {a()})"
        if k == 5:
            return f"({self.r.choice(['-', '~'])}{a()})"
        if k == 6:
            return f"((long) {self.int_expr(d - 1)})"
        if k == 7:
            return f"({self.bool_expr(d - 1)} ? {a()} : {a()})"
        if k == 8:
            c = self.call_method(LONG, d)
            return c if c else self.leaf(LONG)
        if k == 9:
            fn = self.r.choice(["Math.abs({0})", "Math.max({0}, {1})", "Math.min({0}, {1})", "Long.rotateLeft({0}, {2})",
                                "Long.reverse({0})", "Math.floorMod({0}, ({1} | 1L))", "Long.highestOneBit({0})",
                                "Long.parseLong(Long.toString({0}))", "Integer.toUnsignedLong({2})"])
            return fn.format(a(), a(), self.int_expr(d - 1))
        if k == 10:
            arrs = self.arrays(LONG)
            if arrs:
                arr = self.r.choice(arrs)
                return f"{arr.name}[idx({self.int_expr(d - 1)}, {arr.name}.length)]"
            return self.leaf(LONG)
        return f"({self.int_expr(d - 1)} {self.r.choice(['+', '*', '-'])} {a()})"

    def bool_expr(self, d):
        if d <= 0 or self.chance(0.15):
            return self.leaf(BOOL)
        k = self.r.randrange(10)
        if k <= 2:
            t = self.r.choice([INT, INT, LONG, CHAR])
            op = self.r.choice(["<", "<=", ">", ">=", "==", "!="])
            return f"({self.expr(t, d - 1)} {op} {self.expr(t, d - 1)})"
        if k == 3:
            op = self.r.choice(["&&", "||", "^", "&", "|", "==", "!="])
            return f"({self.bool_expr(d - 1)} {op} {self.bool_expr(d - 1)})"
        if k == 4:
            return f"(!{self.bool_expr(d - 1)})"
        if k == 5:
            s = self.str_expr(d - 1)
            fn = self.r.choice(["{0}.equals({1})", "{0}.isEmpty()", "{0}.startsWith({1})", "{0}.endsWith({1})",
                                "{0}.contains({1})", "{2}.equalsIgnoreCase({3})"])
            return "(" + fn.format(s, self.str_expr(d - 1), self.ascii_str(d - 1), self.ascii_str(d - 1)) + ")"
        if k == 6:
            objs = self.objects()
            if objs:
                o = self.r.choice(objs)
                subs = self.subclasses(o.type)
                if subs:
                    return f"({o.name} instanceof {self.r.choice(subs).name})"
                same = [p for p in objs if p.type is o.type]  # == needs related types
                if len(same) > 1:
                    return f"({o.name} == {self.r.choice(same).name})"
            return self.leaf(BOOL)
        if k == 7:
            fn = self.r.choice(["Character.isDigit({0})", "Character.isLetter({0})", "Character.isUpperCase({0})",
                                "Character.isWhitespace({0})", "Character.isLowerCase({0})", "Character.isLetterOrDigit({0})"])
            return fn.format(self.latin1_char(d - 1))
        if k == 8:
            c = self.call_method(BOOL, d)
            return c if c else self.leaf(BOOL)
        arrs = self.arrays(BOOL)
        if arrs:
            arr = self.r.choice(arrs)
            return f"{arr.name}[idx({self.int_expr(d - 1)}, {arr.name}.length)]"
        return self.leaf(BOOL)

    def narrow_expr(self, t, d):
        if d <= 0 or self.chance(0.35):
            return self.leaf(t)
        k = self.r.randrange(5)
        if k == 0 and t == CHAR:
            s = self.str_expr(d - 1)
            return f"at({s}, {self.int_expr(d - 1)})"
        if k == 1:
            arrs = self.arrays(t)
            if arrs:
                arr = self.r.choice(arrs)
                return f"{arr.name}[idx({self.int_expr(d - 1)}, {arr.name}.length)]"
        if k == 2 and t == CHAR:
            c = self.call_method(CHAR, d)
            if c:
                return c
        if k == 3:
            return f"(({t}) {self.long_expr(d - 1)})"
        return f"(({t}) {self.int_expr(d - 1)})"

    def str_expr(self, d):
        if d <= 0 or self.chance(0.25):
            return self.leaf(STR)
        k = self.r.randrange(12)
        s = lambda: self.str_expr(d - 1)
        if k <= 1:
            return f"({s()} + {self.expr(self.r.choice(PRIMS + (STR,)), d - 1)})"
        if k == 2:
            return f'("" + {self.expr(self.r.choice(PRIMS), d - 1)})'
        if k == 3:
            fn = self.r.choice(["String.valueOf({0})", "Integer.toString({0})", "Integer.toHexString({0})",
                                "Integer.toBinaryString({0} & 1023)", "Integer.toString({0}, 7)", "Integer.toOctalString({0})"])
            return fn.format(self.int_expr(d - 1))
        if k == 4:
            fn = self.r.choice(["Long.toString({0})", "Long.toHexString({0})", "String.valueOf({0})", "Long.toString({0}, 36)"])
            return fn.format(self.long_expr(d - 1))
        if k == 5:
            fn = self.r.choice(["{6}.toUpperCase()", "{6}.toLowerCase()", "{0}.trim()", "{0}.concat({1})",
                                "{0}.replace({2}, {3})", "{0}.repeat(idx({4}, 3))", "sub({0}, {4}, {5})", "{0}.substring(0)",
                                "{0}.intern()", "String.valueOf({2})"])
            return fn.format(s(), s(), self.char_lit(), self.char_lit(), self.int_expr(d - 1), self.int_expr(d - 1),
                             self.ascii_str(d - 1))
        if k == 6:
            objs = self.objects()
            if objs:
                return f"{self.r.choice(objs).name}.describe()"
        if k == 7:
            c = self.call_method(STR, d)
            if c:
                return c
        if k == 8:
            arrs = self.arrays(STR)
            if arrs:
                arr = self.r.choice(arrs)
                return f"{arr.name}[idx({self.int_expr(d - 1)}, {arr.name}.length)]"
        if k == 9:
            sbs = self.vars(("StringBuilder",))
            if sbs:
                return f"{self.r.choice(sbs).name}.toString()"
        if k == 10:
            return f"({self.bool_expr(d - 1)} ? {s()} : {s()})"
        return f"({s()} + {s()})"

    # minilib's Character and case mapping are exact for Latin-1 only (see
    # README), so classification and case conversion get Latin-1 input.
    def latin1_char(self, d):
        return f"((char) ({self.narrow_expr(CHAR, d)} & 0xff))"

    def ascii_str(self, d):
        k = self.r.randrange(4)
        if k == 0:
            return self.str_lit()
        if k == 1:
            return f"Integer.toHexString({self.int_expr(d)})"
        if k == 2:
            return f"sub({self.str_lit()}, {self.int_expr(d)}, {self.int_expr(d)})"
        return f"({self.str_lit()} + {self.int_expr(d)})"

    # ---------------------------------------------------------------- statements
    def assignable(self):
        return [v for v in self.vars(PRIMS + (STR,), mutable=True)]

    def stmt(self, d):
        self.budget -= 1
        k = self.r.randrange(22)
        if k <= 2 or d <= 0:
            return self.decl()
        if k <= 5:
            return self.assign()
        if k <= 7:
            return self.print_stmt()
        if k == 8:
            return self.emit(f"chk = chk * 31 + {self.long_expr(3)};")
        if k == 9:
            return self.if_stmt(d)
        if k == 10:
            return self.for_stmt(d)
        if k == 11:
            return self.while_stmt(d)
        if k == 12:
            return self.switch_stmt(d)
        if k == 13:
            return self.array_decl()
        if k == 14:
            return self.array_store()
        if k == 15:
            return self.object_stmt()
        if k == 16:
            return self.builder_stmt()
        if k == 17:
            c = self.call_method(self.r.choice([INT, LONG, STR, BOOL, CHAR]), 3)
            if c:
                return self.emit(f'System.out.println("call " + {c});')
            return self.decl()
        if k == 18:
            return self.do_while(d)
        if k == 19:
            return self.arrow_switch(d)
        return self.assign()

    def decl(self):
        t = self.r.choice(PRIMS + (STR, INT, LONG))
        name = self.fresh("v")
        self.emit(f"{t} {name} = {self.expr(t, 3)};")
        self.declare(name, t)

    def assign(self):
        vs = self.assignable()
        if not vs:
            return self.decl()
        v = self.r.choice(vs)
        t = v.type
        if t == BOOL:
            op = self.r.choice(["=", "&=", "|=", "^="])
            return self.emit(f"{v.name} {op} {self.bool_expr(3)};")
        if t == STR:
            op = self.r.choice(["=", "+="])
            rhs = self.str_expr(3) if op == "=" else self.expr(self.r.choice(PRIMS + (STR,)), 2)
            return self.emit(f"{v.name} {op} {rhs};")
        form = self.r.randrange(4)
        if form == 0:
            return self.emit(f"{v.name} = {self.expr(t, 3)};")
        if form == 1:
            return self.emit(f"{v.name}{self.r.choice(['++', '--'])};")
        op = self.r.choice(["+=", "-=", "*=", "&=", "|=", "^=", "<<=", ">>=", ">>>=", "/=", "%="])
        rhs_t = LONG if t == LONG and self.chance(0.7) else INT
        rhs = self.expr(rhs_t, 2)
        if op in ("/=", "%="):
            rhs = f"({rhs} | 1)"
        return self.emit(f"{v.name} {op} {rhs};")

    def print_stmt(self):
        t = self.r.choice(PRIMS + (STR, STR))
        e = self.expr(t, 3)
        if self.chance(0.4):
            return self.emit(f"System.out.println({e});")
        return self.emit(f'System.out.println("{self.fresh("p")} " + {e});')

    def block(self, d, n=None):
        self.push()
        self.indent += 1
        for _ in range(n if n is not None else self.r.randint(1, 3)):
            if self.budget <= 0:
                break
            self.stmt(d - 1)
        self.indent -= 1
        self.pop()

    def if_stmt(self, d):
        self.emit(f"if ({self.bool_expr(3)}) {{")
        self.block(d)
        if self.chance(0.5):
            self.emit("} else {")
            self.block(d)
        self.emit("}")

    def for_stmt(self, d):
        i = self.fresh("i")
        n = self.r.randint(1, 6)
        self.emit(f"for (int {i} = 0; {i} < {n}; {i}++) {{")
        self.push()
        self.declare(i, INT, mutable=False)
        self.loop_depth += 1
        self.block(d)
        self.loop_depth -= 1
        self.pop()
        self.emit("}")

    def while_stmt(self, d):
        w = self.fresh("w")
        n = self.r.randint(1, 5)
        self.emit(f"int {w} = 0;")
        self.emit(f"while ({w} < {n}) {{")
        self.push()
        self.declare(w, INT, mutable=False)
        self.loop_depth += 1
        self.indent += 1
        self.emit(f"{w}++;")
        self.indent -= 1
        self.block(d)
        self.loop_depth -= 1
        self.pop()
        self.emit("}")

    def do_while(self, d):
        w = self.fresh("w")
        n = self.r.randint(1, 4)
        self.emit(f"int {w} = 0;")
        self.emit("do {")
        self.push()
        self.declare(w, INT, mutable=False)
        self.loop_depth += 1
        self.block(d)
        self.loop_depth -= 1
        self.pop()
        self.emit(f"}} while (++{w} < {n});")

    def switch_stmt(self, d):
        kind = self.r.choice([INT, INT, CHAR, STR])
        if kind == INT:
            dense = self.chance(0.5)
            base = self.r.randint(-5, 5)
            labels = ([base + i for i in range(self.r.randint(2, 6))] if dense else
                      sorted(self.r.sample(range(-100000, 100000), self.r.randint(2, 5))))
            sel = f"({self.int_expr(2)} + 0)"  # + 0 makes a char/byte/short selector an int
            if dense:
                sel = f"Math.floorMod({self.int_expr(2)}, {len(labels) + 1}) + ({base})"
            label_src = [str(x) if x >= 0 else f"({x})" for x in labels]
        elif kind == CHAR:
            chars = self.r.sample("abcxyz012", self.r.randint(2, 5))
            sel = self.narrow_expr(CHAR, 2)
            label_src = [f"'{c}'" for c in chars]
        else:
            words = self.r.sample(WORDS, self.r.randint(2, 4))
            sel = self.str_expr(2)
            label_src = [f'"{w}"' for w in words]
        self.emit(f"switch ({sel}) {{")
        self.indent += 1
        for lab in label_src:
            self.emit(f"case {lab}:")
            self.block(d, self.r.randint(0, 2))
            if self.chance(0.75):
                self.indent += 1
                self.emit("break;")
                self.indent -= 1
        if self.chance(0.7):
            self.emit("default:")
            self.block(d, self.r.randint(0, 2))
        self.indent -= 1
        self.emit("}")

    def arrow_switch(self, d):
        t = self.r.choice([INT, LONG, STR])
        name = self.fresh("v")
        n = self.r.randint(2, 5)
        self.emit(f"{t} {name} = switch (Math.floorMod({self.int_expr(2)}, {n + 1})) {{")
        self.indent += 1
        for i in range(n):
            self.emit(f"case {i} -> {self.expr(t, 2)};")
        self.emit(f"default -> {self.expr(t, 2)};")
        self.indent -= 1
        self.emit("};")
        self.declare(name, t)

    def array_decl(self):
        t = self.r.choice([INT, LONG, CHAR, BYTE, SHORT, BOOL, STR, INT, "grid"])
        name = self.fresh("a")
        n = self.r.randint(1, 8)
        if t == "grid":
            m = self.r.randint(1, 5)
            self.emit(f"int[][] {name} = new int[{n}][{m}];")
            i, j = self.fresh("i"), self.fresh("j")
            self.emit(f"for (int {i} = 0; {i} < {n}; {i}++) for (int {j} = 0; {j} < {m}; {j}++) "
                      f"{name}[{i}][{j}] = {i} * {self.r.randint(1, 9)} - {j} * {self.r.randint(1, 9)};")
            self.declare(name, "int[][]", mutable=False)
            return
        if self.chance(0.5):
            elems = ", ".join(self.expr(t, 2) for _ in range(n))
            self.emit(f"{t}[] {name} = {{{elems}}};")
        else:
            self.emit(f"{t}[] {name} = new {t}[{n}];")
            if t == STR:
                i = self.fresh("i")
                self.emit(f"for (int {i} = 0; {i} < {n}; {i}++) {name}[{i}] = \"s\" + {i};")
        self.declare(name, t + "[]", mutable=False)

    def array_store(self):
        arrs = [v for scope in self.scopes for v in scope if isinstance(v.type, str) and v.type.endswith("[]")
                and v.type[:-2] in PRIMS + (STR,)]
        if not arrs:
            return self.array_decl()
        arr = self.r.choice(arrs)
        et = arr.type[:-2]
        idx = f"idx({self.int_expr(2)}, {arr.name}.length)"
        if et in (INT, LONG, CHAR, BYTE, SHORT) and self.chance(0.3):
            return self.emit(f"{arr.name}[{idx}] {self.r.choice(['+=', '-=', '^='])} {self.int_expr(2)};")
        return self.emit(f"{arr.name}[{idx}] = {self.expr(et, 3)};")

    def object_stmt(self):
        # Class methods never create objects or call methods, so calls
        # cannot recurse without bound.
        if not self.classes or self.in_class:
            return self.decl()
        k = self.r.randrange(4)
        if k <= 1 or not self.objects():
            root = self.r.choice(self.classes)
            choices = [root] + self.subclasses(root)
            actual = self.r.choice(choices)
            name = self.fresh("o")
            self.emit(f"{root.name} {name} = new {actual.name}({self.int_expr(2)});")
            self.declare(name, root, mutable=False)
            if self.implements_shape(actual) and self.chance(0.4):
                sname = self.fresh("sh")
                self.emit(f"Shape {sname} = {name if self.implements_shape(root) else '(Shape) ' + name};")
                self.declare(sname, "Shape", mutable=False)
            return
        o = self.r.choice(self.objects())
        if k == 2:
            fields = self.visible_fields(o.type, INT) + self.visible_fields(o.type, LONG)
            if fields:
                f = self.r.choice(fields)
                ft = INT if f in self.visible_fields(o.type, INT) else LONG
                return self.emit(f"{o.name}.{f} {self.r.choice(['=', '+=', '^='])} {self.expr(ft, 2)};")
        self.emit(f"System.out.println({o.name}.describe() + \" \" + {o.name}.calc({self.int_expr(2)}));")

    def implements_shape(self, info):
        c = info
        while c:
            if c.implements:
                return True
            c = c.parent
        return False

    def builder_stmt(self):
        sbs = self.vars(("StringBuilder",))
        if not sbs or self.chance(0.2):
            name = self.fresh("sb")
            self.emit(f"StringBuilder {name} = new StringBuilder({self.str_expr(1) if self.chance(0.5) else ''});")
            self.declare(name, "StringBuilder", mutable=False)
            return
        sb = self.r.choice(sbs).name
        k = self.r.randrange(6)
        if k <= 2:
            t = self.r.choice(PRIMS + (STR,))
            return self.emit(f"{sb}.append({self.expr(t, 2)});")
        if k == 3:
            return self.emit(f"{sb}.insert(0, {self.str_expr(2)});")
        if k == 4:
            return self.emit(f"{sb}.reverse();")
        return self.emit(f"if ({sb}.length() > 40) {sb}.setLength(idx({self.int_expr(2)}, 40));")

    # ---------------------------------------------------------------- program parts
    def gen_classes(self):
        n = self.r.randint(0, 4)
        shape_used = False
        for i in range(n):
            parent = self.r.choice(self.classes) if self.classes and self.chance(0.7) else None
            info = ClassInfo(f"K{i}", parent)
            if parent:
                parent.children.append(info)
            info.fields = [(f"f{i}_{j}", self.r.choice([INT, INT, LONG, SHORT, BYTE, CHAR, BOOL]))
                           for j in range(self.r.randint(1, 4))]
            info.implements = self.chance(0.3)
            shape_used |= info.implements
            self.classes.append(info)
        if shape_used:
            self.emit("interface Shape {")
            self.indent += 1
            self.emit("int area(int k);")
            self.indent -= 1
            self.emit("}")
            self.emit("")
        for info in self.classes:
            self.gen_class(info)
        self.classes = [c for c in self.classes if c.parent is None]

    def gen_class(self, info):
        ext = f" extends {info.parent.name}" if info.parent else ""
        imp = " implements Shape" if info.implements else ""
        self.emit(f"static class {info.name}{ext}{imp} {{")
        self.indent += 1
        self.in_class = info
        self.emit("static int made;")
        if self.chance(0.6):
            self.emit(f'static {{ System.out.println("init {info.name}"); }}')
        for f, t in info.fields:
            self.emit(f"{t} {f};")
        self.push()
        visible = []
        c = info
        while c:
            for f, t in c.fields:
                visible.append((f, t))
            c = c.parent
        for f, t in visible:
            self.declare(f, t)
        self.emit(f"{info.name}(int seed) {{")
        self.indent += 1
        if info.parent:
            self.emit(f"super(seed {self.r.choice(['+', '-', '^'])} {self.r.randint(1, 99)});")
        self.emit("made++;")
        self.push()
        self.declare("seed", INT, mutable=False)
        saved_methods = self.methods
        self.methods = []
        for f, t in info.fields:
            self.emit(f"{f} = {self.expr(t, 2)};")
        self.pop()
        self.indent -= 1
        self.emit("}")
        if info.parent is None or self.chance(0.6):
            self.emit("int calc(int x) {")
            self.indent += 1
            self.push()
            self.declare("x", INT)
            self.budget = 3
            for _ in range(self.r.randint(0, 2)):
                self.stmt(1)
            body = self.int_expr(3)
            if info.parent is not None and self.chance(0.6):
                body = f"({body} + super.calc(x))"
            self.emit(f"return {body};")
            self.pop()
            self.indent -= 1
            self.emit("}")
        if info.parent is None or self.chance(0.5):
            self.emit("String describe() {")
            self.indent += 1
            self.push()
            parts = " + \",\" + ".join(f for f, _ in visible[:3])
            sup = ' + "/" + super.describe()' if info.parent and self.chance(0.5) else ""
            self.emit(f'return "{info.name}(" + {parts} + ")"{sup};')
            self.pop()
            self.indent -= 1
            self.emit("}")
        if info.implements:
            self.emit("public int area(int k) {")
            self.indent += 1
            self.push()
            self.declare("k", INT)
            self.emit(f"return {self.int_expr(3)};")
            self.pop()
            self.indent -= 1
            self.emit("}")
        self.methods = saved_methods
        self.pop()
        self.in_class = None
        self.indent -= 1
        self.emit("}")
        self.emit("")

    def gen_static_fields(self):
        for _ in range(self.r.randint(1, 5)):
            t = self.r.choice(PRIMS + (STR,))
            name = self.fresh("s")
            self.emit(f"static {t} {name} = {self.expr(t, 2)};")
            self.declare(name, t)

    def gen_method(self, k):
        ret = self.r.choice([INT, INT, LONG, STR, BOOL, CHAR])
        params = [self.r.choice([INT, LONG, STR, BOOL, CHAR, BYTE, SHORT]) for _ in range(self.r.randint(0, 3))]
        name = f"m{k}"
        plist = ", ".join(f"{t} p{i}" for i, t in enumerate(params))
        self.emit(f"static {ret} {name}({plist}) {{")
        self.indent += 1
        self.push()
        for i, t in enumerate(params):
            self.declare(f"p{i}", t)
        self.budget = self.r.randint(2, 8)
        self.call_loop_limit = 0
        while self.budget > 0:
            self.stmt(2)
        self.call_loop_limit = 1
        self.emit(f"return {self.expr(ret, 3)};")
        self.pop()
        self.indent -= 1
        self.emit("}")
        self.emit("")
        self.methods.append((name, ret, params))

    def gen_part(self, k, crash):
        self.emit(f"static void part{k}() {{")
        self.indent += 1
        self.push()
        self.budget = self.r.randint(10, 30)
        while self.budget > 0:
            self.stmt(3)
        # Dump the part's state so any wrong intermediate value shows up.
        live = [v for scope in self.scopes[1:] for v in scope if v.type in PRIMS + (STR,)]
        for i in range(0, len(live), 8):
            parts = ' + " " + '.join(v.name for v in live[i:i + 8])
            self.emit(f'System.out.println("state{k} " + {parts});')
        if crash:
            self.emit_crash()
        self.pop()
        self.indent -= 1
        self.emit("}")
        self.emit("")

    def emit_crash(self):
        k = self.r.randrange(5)
        self.emit('System.out.println("about to stop");')
        if k == 0:
            self.emit("System.out.println(10 / (zero + zero));")
        elif k == 1:
            self.emit("int[] small = new int[2];")
            self.emit("small[zero + 2] = 1;")
        elif k == 2:
            self.emit("String nothing = zero == 0 ? null : \"x\";")
            self.emit("System.out.println(nothing.length());")
        elif k == 3:
            self.emit("Object str = \"text\";")
            self.emit("System.out.println(((StringBuilder) str).length());")
        else:
            self.emit(f"System.exit({self.r.randint(0, 9)} + zero);")

    def program(self):
        self.emit(f"public class {self.cls} {{")
        self.indent += 1
        self.emit("static long chk;")
        self.emit("static int zero;")
        self.emit("")
        self.emit("static int idx(int i, int n) { return (i & 0x7fffffff) % n; }")
        self.emit("static int div(int a, int b) { return b == 0 ? a : a / b; }")
        self.emit("static int rem(int a, int b) { return b == 0 ? a : a % b; }")
        self.emit("static long ldiv(long a, long b) { return b == 0 ? a : a / b; }")
        self.emit("static long lrem(long a, long b) { return b == 0 ? a : a % b; }")
        self.emit("static char at(String s, int i) { return s.isEmpty() ? '?' : s.charAt(idx(i, s.length())); }")
        self.emit("static String sub(String s, int a, int b) {")
        self.emit("    int x = idx(a, s.length() + 1), y = idx(b, s.length() + 1);")
        self.emit("    return x <= y ? s.substring(x, y) : s.substring(y, x);")
        self.emit("}")
        self.emit("static int rec(int n, int acc) { return n <= 0 ? acc : rec(n - 1, acc * 31 + n); }")
        self.emit("")
        self.methods = [("rec", INT, [INT, INT])]
        self.gen_static_fields()
        self.emit("")
        self.gen_classes()
        saved = self.methods
        self.methods = list(saved)
        for k in range(self.r.randint(1, 5)):
            self.gen_method(k)
        parts = self.r.randint(1, 4)
        crash_part = self.r.randrange(parts) if self.chance(0.06) else -1
        for k in range(parts):
            self.gen_part(k, k == crash_part)
        self.emit("public static void main(String[] args) {")
        self.indent += 1
        for k in range(parts):
            self.emit(f"part{k}();")
        self.emit('System.out.println("chk " + chk);')
        for info in self.all_classes():
            self.emit(f'System.out.println("{info.name}.made " + {info.name}.made);')
        self.indent -= 1
        self.emit("}")
        self.indent -= 1
        self.emit("}")
        return "\n".join(self.lines) + "\n"

    def all_classes(self):
        out = []
        for c in self.classes:
            out.append(c)
            out.extend(self.subclasses(c))
        return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--seed", type=int, default=1, help="first seed; program i uses seed + i")
    ap.add_argument("--count", type=int, default=1)
    ap.add_argument("--out", required=True, help="output directory")
    args = ap.parse_args()
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    for i in range(args.count):
        seed = args.seed + i
        name = f"Gen{seed:06d}"
        src = Gen(random.Random(seed), name).program()
        (out / f"{name}.java").write_text(src, encoding="utf-8")
    print(f"genprog: wrote {args.count} programs to {out}")


if __name__ == "__main__":
    main()
