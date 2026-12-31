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
]


def found(words):
    lines = [rabbitizer.Instruction(word, category=GTE).disassemble() for word in words]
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

    def test_proofs(self):
        for reason, words in PROOFS:
            with self.subTest(reason, words=words):
                self.assertEqual(found(words), {reason: PROOF})


@needs_game
class Game(unittest.TestCase):
    def test_table_of_the_document(self):
        found = [row for folder in ("game", "assembly") for row in survey(f"asm/us/main/{folder}")]
        for addresses, counts in {
            range(0x80011628, 0x80038B40): (402, 0, 2),
            range(0x80038B40, 0x80045750): (96, 70, 24),
            range(0x8005D370, 0x8005DDC4): (3, 2, 1),
        }.items():
            rows = [{kind for kind, _ in reasons} for name, _, reasons in found if original.address_of(name) in addresses]
            proven = sum(PROOF in kinds for kinds in rows)
            self.assertEqual((len(rows), proven, sum(kinds == {HINT} for kinds in rows)), counts)
        self.assertFalse([name for name, _, reasons in survey("asm/us/warpscus") if reasons])


if __name__ == "__main__":
    unittest.main()
