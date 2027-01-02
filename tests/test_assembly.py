import sys
import unittest

import rabbitizer

sys.path.insert(0, "tools")
import original
import psyq_object
from find_assembly import HINT, PROOF, reasons, survey
from needs_game import needs_game
from test_compiler import compile_text

C_WITHOUT_PROOF = {
    "64-bit shifts": "long long f(long long a, int n) { return (a << n) + (a >> n); }",
    "unsigned 64-bit shift": "unsigned long long f(unsigned long long a, int n) { return a >> n; }",
    "64-bit constant": "long long f(void) { return 5; }",
    "double": "double f(void) { return 1.0; }",
    "call that never returns": "void exit(int); void f(int x) { if (x) x = x * 3; exit(x); }",
    "pointer that never returns": "void (*stop)(int) __attribute__((noreturn)); void f(void) { stop(1); }",
    "call of a constant address": "int f(int x) { return ((int (*)(int))0xA0)(x); }",
    "endless loop": "extern volatile int x; void f(void) { for (;;) x++; }",
    "negative numbers": "int f(int a, int b) { return a < 0 ? -a : -b - a; }",
    "division": "int f(int a, int b) { return a / b + a % 7; }",
    "computed jump": "int f(int i) { static void *to[] = {&&a, &&b}; goto *to[i]; a: return 1; b: return 2; }",
    "register of the file": 'register int *stack asm("$22"); int *f(int n) { return n == 31 ? --stack : &stack[n]; }',
    "interrupt register": 'register int x asm("$26"); int f(int i) { x += i; return x; }',
    "global pointer": 'register int x asm("$28"); int f(int i) { x += i; return x; }',
    "temporary register": 'register int x asm("$9"); void f(int i) { x = i; }',
    "large offset": "extern char t[]; void f(int i, int x) { t[i + 0x12345] = x; }",
    "load at a branch": "int f(int *a, int x) { int y = 5; if (x) y = a[3]; else a[1] = 2; return y; }",
    "load in front of a call": "void g(int, int); void f(int *a) { g(a[1], a[2]); }",
    "product at a branch": "int f(int a, int b, int c) { if (c) a = a * b; return a; }",
    "load at the end": 'register int x asm("$9"); void f(int *a) { x = a[3]; }',
    "64-bit squares": "int f(int a, int b) { return ((long long)a * a + (long long)b * b) >> 1; }",
    "both halves": "void f(int a, int *to) { long long x = (long long)a * a; to[0] = x; to[1] = x >> 32; }",
    "both halves of an unsigned product": "unsigned f(unsigned a, unsigned b) { unsigned long long x = (unsigned long long)a * b; return x + (x >> 32); }",
    "product and rest": "int f(int a, int b) { return a * b + a % b; }",
    "quotient of bytes": "int f(unsigned char a, unsigned char b) { return a / b; }",
    "divisor that is not zero": "int f(int a, int b) { b |= 1; return a / b; }",
    "large stack": "void g(char *); void f(void) { char a[40000]; g(a); }",
    "way back in a register": 'register int ra asm("$31"); register int *v asm("$3"); void g(void); void f(void) { v[9] = ra; g(); ra = v[9]; }',
    "call that is the end": "void g(void) __attribute__((noreturn)); void f(void) { g(); }",
    "condition changed for one way": "int f(int x) { if (x < 0) return x * 2; return 7; }",
    "condition changed for both ways": "int g(int); int f(int x) { int y = x << 1; if (x < 0) return y + 1; return y ^ 5; }",
    "bits one after the other": "int f(int x) { x <<= 20; if (x < 0) { x <<= 1; if (x < 0) return x >> 3; return x >> 9; } x <<= 1; return x >> 20; }",
    "step that is taken back": "int f(int x, int end) { while (x != end) x += 4; return x; }",
    "step of any size": "int f(int x, int step) { do x += step; while (x < 0); return x; }",
    "step backwards": "int f(int x, int n) { while (x != 5) x -= n; return x; }",
    "product of another way": "int r(void); int f(int a, int b) { int k = r() / 10; if (k) return a / 10; return a * b; }",
}

GTE = rabbitizer.InstrCategory.R3000GTE

# Instruction words
PROOFS = [
    ("jumps with a branch that is always taken", [0x04010003, 0, 0x03E00008, 0]),
    ("jumps with a branch that is always taken", [0x10000003, 0, 0x03E00008, 0]),
    ("runs on into the next function", [0x03E00008, 0, 0x24420001]),
    ("uses $at as an ordinary register", [0x8C810004, 0, 0x03E00008, 0x00201021]),
    ("uses $at as an ordinary register", [0x90810004, 0, 0x03E00008, 0x00201021]),
    ("uses $at as an ordinary register", [0x00000812, 0x03E00008, 0x00201021]),
    ("reads $at before anything set it", [0x03E00008, 0x00201021]),
    ("calculates with a stop on overflow", [0x00851020, 0x03E00008, 0]),
    ("calculates with a stop on overflow", [0x20820001, 0x03E00008, 0]),
    ("calculates with a stop on overflow", [0x00851022, 0x03E00008, 0]),
    ("calculates with a stop on overflow", [0x00041022, 0x03E00008, 0]),
    ("loads in the slot of a jump", [0x03E00008, 0x8C820000]),
    ("loads in the slot of a jump", [0x14A00002, 0x80820000, 0, 0x03E00008, 0]),
    ("loads in the slot of a jump", [0x00850018, 0x03E00008, 0x00001012]),
    ("loads in the slot of a jump", [0x00850018, 0x03E00008, 0x00001010]),
    ("loads in the slot of a jump", [0x03E00008, 0x84820000]),
    ("loads in the slot of a jump", [0x03E00008, 0x94820000]),
    ("loads in the slot of a jump", [0x03E00008, 0x88820003]),
    ("loads in the slot of a jump", [0x03E00008, 0x98820000]),
    ("divides without a check for zero", [0x0085001A, 0x00001012, 0x03E00008, 0]),
    ("divides without a check for zero", [0x0085001B, 0x00001012, 0x03E00008, 0]),
    ("divides without a check for zero", [0x0085001A, 0, 0, 0, 0x0007000D, 0x00001012, 0x03E00008, 0]),
    ("calls without a place on the stack", [0x0C000000, 0, 0x03E00008, 0]),
    ("calls without a place on the stack", [0x0C000000, 0, 0x03E00008, 0x27BD0018]),
    ("calls without a place on the stack", [0x0080F809, 0, 0x03E00008, 0]),
    ("changes the register of a branch for both ways", [0x04800003, 0x00042040, 0x03E00008, 0x00801021, 0x03E00008, 0x00041040]),
    ("changes the register of a branch for both ways", [0x00801021, 0x04800001, 0x00042040, 0, 0x03E00008, 0x00441021]),
    ("changes the register of a branch for both ways", [0x00041040, 0x0480FFFE, 0x00042040, 0x03E00008, 0x00441021]),
]

HINTS = [
    ("reads $v1 before anything set it", [0x03E00008, 0x00601021]),
    ("loads zero with addiu", [0x24020000, 0x03E00008, 0]),
    ("overwrites $s6 without saving", [0x26D60004, 0x02C01021, 0x03E00008, 0]),
    ("uses $gp as an ordinary register", [0x279C0004, 0x03E00008, 0x03801021]),
    ("uses the registers of the interrupt handler", [0x241A0001, 0x03E00008, 0x03401021]),
    ("leaves results in $t1", [0x24090001, 0x03E00008, 0x00801021]),
    ("only sets registers that a C function cannot return", [0x24840001, 0x03E00008, 0]),
    ("jumps through an unusual register", [0x00800008, 0]),
    ("uses the geometry coprocessor", [0x4A180001, 0x03E00008, 0]),
    ("reads the low half of a product first", [0x00850018, 0x00001012, 0x00001810, 0x03E00008, 0x00431026]),
    ("reads the low half of a product first", [0x00850019, 0x00001012, 0x00001810, 0x03E00008, 0x00431026]),
]


# Small changes that take the proof away
NOT_PROOFS = {
    "load in front of the jump": [0x8C820000, 0x03E00008, 0],
    "high half first": [0x00850018, 0x00001810, 0x00001012, 0x03E00008, 0x00431026],
    "product, then rest": [0x00850018, 0x00001012, 0x0085001A, 0x14A00002, 0, 0x0007000D, 0x00001810, 0x03E00008, 0x00431026],
    "halves on two ways": [0x00850018, 0x00001012, 0x14400002, 0, 0x00001010, 0x03E00008, 0],
    "slot takes a step": [0x04800003, 0x24840004, 0x03E00008, 0x00801021, 0x03E00008, 0x00041040],
    "register set before it is read": [0x04800003, 0x00042040, 0x00052021, 0x00801021, 0x00041040, 0x03E00008, 0],
    "quotient and rest": [0x0085001A, 0x14A00002, 0, 0x0007000D, 0x00001012, 0x00001810, 0x03E00008, 0x00431026],
    "call with a place on the stack": [0x27BDFFE8, 0x0C000000, 0, 0x03E00008, 0x27BD0018],
    "slot changes another register": [0x04800003, 0x00052840, 0x03E00008, 0x00801021, 0x03E00008, 0x00041040],
    "slot sets the register anew": [0x04800003, 0x00052040, 0x03E00008, 0x00801021, 0x03E00008, 0x00041040],
    "only the branch needs it": [0x04800003, 0x00042040, 0x03E00008, 0x00A01021, 0x03E00008, 0x00041040],
    "only the next line needs it": [0x04800003, 0x00042040, 0x03E00008, 0x00801021, 0x03E00008, 0x00051040],
}


def lines_of(words, start=0x80010000):
    for address, word in enumerate(words):
        instruction = rabbitizer.Instruction(word, vram=start + 4 * address, category=GTE)
        yield instruction.disassemble(f".L{instruction.getBranchVramGeneric():08X}" if instruction.isBranch() else None)


def found(words):
    lines = list(lines_of(words))
    code = [(line.split()[0], " ".join(line.split()[1:])) for line in lines]
    return dict((reason, kind) for kind, reason in reasons(0x80010000, code))


class Reasons(unittest.TestCase):
    def test_c_gives_no_proof(self):
        for title, text in C_WITHOUT_PROOF.items():
            with self.subTest(title):
                code = psyq_object.read(compile_text(text + "\n")[0])[0][".text"].content
                words = [int.from_bytes(code[i : i + 4], "little") for i in range(0, len(code), 4)]
                while not words[-1] and words[-2] != 0x03E00008:
                    words.pop()
                self.assertNotIn(PROOF, found(words).values())

    def test_hints(self):
        for reason, words in HINTS:
            with self.subTest(reason):
                self.assertEqual(found(words).get(reason), HINT)
                self.assertNotIn(PROOF, found(words).values())

    def test_data_behind_the_code(self):
        for address, kinds in ((0x8001000C, [HINT]), (0x80010018, [HINT]), (0x8001001C, [])):
            code = [("lw", f"$v0, %lo(D_{address:08X})($a0)"), ("jr", "$ra"), ("nop", "")]
            self.assertEqual([kind for kind, _ in reasons(0x80010000, code)], kinds)

    def test_close_to_a_proof(self):
        for title, words in NOT_PROOFS.items():
            with self.subTest(title):
                self.assertNotIn(PROOF, found(words).values())
                self.assertNotIn("reads the low half of a product first", found(words))

    def test_proofs(self):
        for reason, words in PROOFS:
            with self.subTest(reason, words=words):
                self.assertEqual(found(words), {reason: PROOF})

    def test_coprocessor_in_a_slot(self):
        for word in (0x48841000, 0x48020800, 0x48C41000, 0x48421000, 0xC8820000, 0xE8820000):
            with self.subTest(f"{word:08X}"):
                self.assertEqual(found([0x03E00008, word]).get("loads in the slot of a jump"), PROOF)


@needs_game
class Game(unittest.TestCase):
    def test_table_of_the_document(self):
        found = [row for folder in ("game", "assembly") for row in survey(f"asm/us/main/{folder}")]
        for addresses, counts in {
            range(0x80011628, 0x80038B40): (402, 0, 2),
            range(0x80038B40, 0x80045750): (96, 78, 18),
            range(0x8005D370, 0x8005DDC4): (3, 3, 0),
        }.items():
            rows = [{kind for kind, _ in reasons} for name, _, reasons in found if original.address_of(name) in addresses]
            proven = sum(PROOF in kinds for kinds in rows)
            self.assertEqual((len(rows), proven, sum(kinds == {HINT} for kinds in rows)), counts)
        self.assertFalse([name for name, _, reasons in survey("asm/us/warpscus") if reasons])


if __name__ == "__main__":
    unittest.main()
