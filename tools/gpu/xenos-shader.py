#!/usr/bin/env python3
"""xenos-shader: assembler and disassembler for Xenos shader microcode (GPU plan step 2.3).

Every instruction is written with all fields that are not zero, so the text and the words convert into each
other exactly. Field layouts follow freedreno's instr-a2xx.h (XenonCoreGraphics/src/instr-a2xx.h).

  xenos-shader.py dis [--kind vs|ps] [FILE]     hex words (one or more per line, # comments) to text
  xenos-shader.py asm [FILE]                    text to hex words
  xenos-shader.py extract FILE                  the shaders in a PM4 stream (IM_LOAD_IMMEDIATE), as text
  xenos-shader.py --selftest

A program is a control flow part (pairs of CF instructions, 3 words per pair) and then 3-word instructions.
An exec instruction names instructions by label and says for each whether it is a fetch or ALU:

  cf alloc size=1 buffer=position
  cf exec_end at=L2 count=2 type=fa
  L2:
  vfetch dst=r1.xyzw src=r0.x const=60 format=57 stride=8 ...
  alu ...

Exit status 1 for malformed input; errors name the line.
"""
import os
import re
import sys

CF_OPS = ["nop", "exec", "exec_end", "cond_exec", "cond_exec_end", "cond_pred_exec", "cond_pred_exec_end",
          "loop_start", "loop_end", "cond_call", "return", "cond_jmp", "alloc", "cond_exec_pred_clean",
          "cond_exec_pred_clean_end", "mark_vs_fetch_done"]
EXEC = {1, 2, 3, 4, 5, 6, 13, 14}
EXEC_END = {2, 4, 6, 14}
SCALAR = {0: "adds", 1: "add_prevs", 2: "muls", 3: "mul_prevs", 4: "mul_prev2s", 5: "maxs", 6: "mins", 7: "setes",
          8: "setgts", 9: "setgtes", 10: "setnes", 11: "fracs", 12: "truncs", 13: "floors", 14: "exp_ieee",
          15: "log_clamp", 16: "log_ieee", 17: "recip_clamp", 18: "recip_ff", 19: "recip_ieee", 20: "recipsq_clamp",
          21: "recipsq_ff", 22: "recipsq_ieee", 23: "movas", 24: "mova_floors", 25: "subs", 26: "sub_prevs",
          27: "pred_setes", 28: "pred_setnes", 29: "pred_setgts", 30: "pred_setgtes", 31: "pred_set_invs",
          32: "pred_set_pops", 33: "pred_set_clrs", 34: "pred_set_restores", 35: "killes", 36: "killgts",
          37: "killgtes", 38: "killnes", 39: "killones", 40: "sqrt_ieee", 42: "mul_const_0", 43: "mul_const_1",
          44: "add_const_0", 45: "add_const_1", 46: "sub_const_0", 47: "sub_const_1", 48: "sin", 49: "cos",
          50: "retain_prev"}
VECTOR = {0: "addv", 1: "mulv", 2: "maxv", 3: "minv", 4: "setev", 5: "setgtv", 6: "setgtev", 7: "setnev", 8: "fracv",
          9: "truncv", 10: "floorv", 11: "muladdv", 12: "cndev", 13: "cndgtev", 14: "cndgtv", 15: "dot4v", 16: "dot3v",
          17: "dot2addv", 18: "cubev", 19: "max4v", 20: "pred_sete_pushv", 21: "pred_setne_pushv",
          22: "pred_setgt_pushv", 23: "pred_setgte_pushv", 24: "killev", 25: "killgtv", 26: "killgtev", 27: "killnev",
          28: "dstv", 29: "movav"}

# (name, bit offset in the 96-bit instruction, width). Bit 0 is the lowest bit of word 0.
ALU = [("vector_dest", 0, 6), ("vector_dest_rel", 6, 1), ("low_precision", 7, 1), ("scalar_dest", 8, 6),
       ("scalar_dest_rel", 14, 1), ("export", 15, 1), ("vector_mask", 16, 4), ("scalar_mask", 20, 4),
       ("vector_clamp", 24, 1), ("scalar_clamp", 25, 1), ("scalar_op", 26, 6),
       ("src3_swiz", 32, 8), ("src2_swiz", 40, 8), ("src1_swiz", 48, 8), ("src3_neg", 56, 1), ("src2_neg", 57, 1),
       ("src1_neg", 58, 1), ("pred", 59, 2), ("relative", 61, 1), ("const1_abs", 62, 1), ("const0_abs", 63, 1),
       ("src3_reg", 64, 6), ("src3_regsel", 70, 1), ("src3_abs", 71, 1), ("src2_reg", 72, 6), ("src2_regsel", 78, 1),
       ("src2_abs", 79, 1), ("src1_reg", 80, 6), ("src1_regsel", 86, 1), ("src1_abs", 87, 1), ("vector_op", 88, 5),
       ("src3_sel", 93, 1), ("src2_sel", 94, 1), ("src1_sel", 95, 1)]
VFETCH = [("opcode", 0, 5), ("src", 5, 6), ("src_am", 11, 1), ("dst", 12, 6), ("dst_am", 18, 1), ("must_be_one", 19, 1),
          ("const", 20, 5), ("const_sel", 25, 2), ("res0", 27, 3), ("src_swiz", 30, 2),
          ("dst_swiz", 32, 12), ("signed", 44, 1), ("integer", 45, 1), ("signed_rf", 46, 1), ("res1", 47, 1),
          ("format", 48, 6), ("res2", 54, 1), ("exp_adjust", 55, 7), ("res3", 62, 1), ("pred_select", 63, 1),
          ("stride", 64, 8), ("offset", 72, 8), ("res4", 80, 8), ("res5", 88, 7), ("pred_cond", 95, 1)]
TFETCH = [("opcode", 0, 5), ("src", 5, 6), ("src_am", 11, 1), ("dst", 12, 6), ("dst_am", 18, 1), ("fetch_valid_only", 19, 1),
          ("const", 20, 5), ("denorm", 25, 1), ("src_swiz", 26, 6),
          ("dst_swiz", 32, 12), ("mag_filter", 44, 2), ("min_filter", 46, 2), ("mip_filter", 48, 2), ("aniso_filter", 50, 3),
          ("arb_filter", 53, 3), ("vol_mag", 56, 2), ("vol_min", 58, 2), ("use_comp_lod", 60, 1), ("use_reg_lod", 61, 2),
          ("pred_select", 63, 1), ("use_gradients", 64, 1), ("sample_loc", 65, 1), ("lod_bias", 66, 7), ("res0", 73, 7),
          ("off_x", 80, 5), ("off_y", 85, 5), ("off_z", 90, 5), ("pred_cond", 95, 1)]
CF_EXEC = [("at", 0, 9), ("res0", 9, 3), ("count", 12, 3), ("yield", 15, 1), ("serialize", 16, 12), ("vc", 28, 6),
           ("bool", 34, 8), ("cond", 42, 1), ("abs", 43, 1)]
CF_LOOP = [("target", 0, 10), ("res0", 10, 6), ("loop", 16, 5), ("res1", 21, 22), ("abs", 43, 1)]
CF_JMP = [("target", 0, 10), ("res0", 10, 3), ("force", 13, 1), ("pred_jmp", 14, 1), ("res1", 15, 18), ("dir", 33, 1),
          ("bool", 34, 8), ("cond", 42, 1), ("abs", 43, 1)]
CF_ALLOC = [("size", 0, 4), ("res0", 4, 36), ("no_serial", 40, 1), ("buffer", 41, 2), ("mode", 43, 1)]
CF_RAW = [("raw", 0, 44)]
BUFFERS = ["none", "position", "param", "memory"]
NAMED = {"scalar_op": SCALAR, "vector_op": VECTOR}
SWIZZLE8 = {"src1_swiz", "src2_swiz", "src3_swiz"}      # 2 bits per component, relative to the component
MASKS = {"vector_mask", "scalar_mask"}


class Bad(Exception):
    pass


def check_layouts():
    """Each layout covers its bits exactly once (a hole or an overlap would break the exact round trip)."""
    for layout, bits in ((ALU, 96), (VFETCH, 96), (TFETCH, 96), (CF_EXEC, 44), (CF_LOOP, 44), (CF_JMP, 44),
                         (CF_ALLOC, 44), (CF_RAW, 44)):
        used = [0] * bits
        for _, offset, width in layout:
            for bit in range(offset, offset + width):
                used[bit] += 1
        if any(count != 1 for count in used):
            raise AssertionError("layout does not cover its bits once")


def cf_layout(opcode):
    if opcode in EXEC:
        return CF_EXEC
    if opcode in (7, 8):
        return CF_LOOP
    if opcode in (9, 10, 11):
        return CF_JMP
    if opcode == 12:
        return CF_ALLOC
    return CF_RAW


def letters(value, count=4):
    """A 2-bit-per-component swizzle relative to the component, as letters (bijective)."""
    return "".join("xyzw"[(((value >> (2 * i)) & 3) + i) & 3] for i in range(count))


def unletters(text):
    value = 0
    for i, letter in enumerate(text):
        value |= ((("xyzw".index(letter)) - i) & 3) << (2 * i)
    return value


def mask_text(value):
    return "".join("xyzw"[i] if value & (1 << i) else "_" for i in range(4))


def mask_value(text):
    value = 0
    for i, letter in enumerate(text):
        if letter == "xyzw"[i]:
            value |= 1 << i
        elif letter != "_":
            raise ValueError
    return value


def fields_text(layout, value):
    """The non-zero fields of an instruction, in layout order."""
    out = []
    for name, offset, width in layout:
        v = (value >> offset) & ((1 << width) - 1)
        if v == 0:
            continue
        if name in NAMED and v in NAMED[name]:
            out.append("%s=%s" % (name, NAMED[name][v]))
        elif name in SWIZZLE8:
            out.append("%s=%s" % (name, letters(v)))
        elif name in MASKS:
            out.append("%s=%s" % (name, mask_text(v)))
        elif name == "buffer":
            out.append("buffer=%s" % BUFFERS[v])
        else:
            out.append("%s=%d" % (name, v))
    return out


def parse_fields(layout, words, where):
    table = {name: (offset, width) for name, offset, width in layout}
    value, seen = 0, set()
    for word in words:
        if "=" not in word:
            raise Bad("%s: expected name=value, got %r" % (where, word))
        name, text = word.split("=", 1)
        if name not in table:
            raise Bad("%s: unknown field %r" % (where, name))
        if name in seen:
            raise Bad("%s: field %r given twice" % (where, name))
        seen.add(name)
        offset, width = table[name]
        try:
            if name in NAMED and not re.fullmatch(r"\d+", text):
                v = {n: k for k, n in NAMED[name].items()}[text]
            elif name in SWIZZLE8 and re.fullmatch(r"[xyzw]{4}", text):
                v = unletters(text)
            elif name in MASKS and re.fullmatch(r"[xyzw_]{4}", text):
                v = mask_value(text)
            elif name == "buffer" and text in BUFFERS:
                v = BUFFERS.index(text)
            else:
                v = int(text, 0)
        except (KeyError, ValueError):
            raise Bad("%s: bad value %r for %s" % (where, text, name))
        if v < 0 or v >> width:
            raise Bad("%s: %s=%s does not fit in %d bits" % (where, name, text, width))
        value |= v << offset
    return value


# ---- Disassembly ----

def cf_list(words):
    """The CF instructions (opcode, 44-bit body) and the slot where the other instructions start."""
    slots = len(words) // 3
    end = slots
    out = []
    slot = 0
    while slot < end:
        lo, mid, hi = words[3 * slot:3 * slot + 3]
        for bits in (lo | ((mid & 0xFFFF) << 32), (mid >> 16) | (hi << 16)):
            opcode = (bits >> 44) & 15
            body = bits & ((1 << 44) - 1)
            out.append((opcode, body))
            if opcode in EXEC and (body >> 12) & 7 and (body & 0x1FF) < end:
                end = max(slot + 1, body & 0x1FF)
        slot += 1
    return out, end


def disassemble(words):
    if len(words) == 0 or len(words) % 3:
        raise Bad("the program is not a multiple of 3 words")
    cfs, first = cf_list(words)
    slots = len(words) // 3
    kinds = {}
    for opcode, body in cfs:
        if opcode in EXEC:
            address, count, serialize = body & 0x1FF, (body >> 12) & 7, (body >> 16) & 0xFFF
            for k in range(count):
                if address + k < slots:
                    kinds.setdefault(address + k, "fetch" if (serialize >> (2 * k)) & 1 else "alu")
    out = []
    for opcode, body in cfs:
        fields = fields_text(cf_layout(opcode), body)
        fields = [("at=L%s" % f[3:]) if f.startswith("at=") else f for f in fields]
        if opcode in EXEC and (body & 0x1FF) == 0:
            fields.insert(0, "at=L0")
        out.append("cf %s %s" % (CF_OPS[opcode], " ".join(fields)) if fields else "cf %s" % CF_OPS[opcode])
    for slot in range(first, slots):
        a, b, c = words[3 * slot:3 * slot + 3]
        value = a | (b << 32) | (c << 64)
        out.append("L%d:" % slot)
        if kinds.get(slot) == "fetch":
            if value & 31 == 0:
                name, layout = "vfetch", VFETCH
            else:
                name, layout = "tfetch", TFETCH
        else:
            name, layout = "alu", ALU
        out.append("  %s %s" % (name, " ".join(fields_text(layout, value))))
    return out


# ---- Assembly ----

def assemble(lines):
    cfs, instructions, labels = [], [], {}
    for number, line in enumerate(lines, 1):
        text = line.split(";", 1)[0].split("#", 1)[0].strip()
        where = "line %d" % number
        if not text:
            continue
        match = re.fullmatch(r"L(\w+):", text)
        if match:
            if match.group(1) in labels:
                raise Bad("%s: label L%s defined twice" % (where, match.group(1)))
            labels[match.group(1)] = len(instructions)
            continue
        words = text.split()
        if words[0] == "cf":
            if instructions or len(words) < 2 or words[1] not in CF_OPS:
                raise Bad("%s: unknown or misplaced CF instruction" % where)
            opcode = CF_OPS.index(words[1])
            cfs.append((opcode, words[2:], where))
        elif words[0] in ("alu", "vfetch", "tfetch"):
            layout = {"alu": ALU, "vfetch": VFETCH, "tfetch": TFETCH}[words[0]]
            value = parse_fields(layout, words[1:], where)
            if words[0] == "vfetch" and value & 31:
                raise Bad("%s: vfetch needs opcode 0" % where)
            if words[0] == "tfetch" and value & 31 == 0:
                raise Bad("%s: tfetch needs a non-zero opcode" % where)
            instructions.append(value)
        else:
            raise Bad("%s: unknown instruction %r" % (where, words[0]))
    if len(cfs) % 2:
        cfs.append((0, [], "the end of the CF part"))
    start = len(cfs) // 2
    if not any(opcode in EXEC_END for opcode, _, _ in cfs):
        raise Bad("the program has no end (exec_end, cond_exec_end, ...)")
    packed = []
    for opcode, words, where in cfs:
        layout = cf_layout(opcode)
        converted = []
        for word in words:
            if opcode in EXEC and word.startswith("at=L"):
                label = word[4:]
                if label in labels:
                    converted.append("at=%d" % (start + labels[label]))
                elif re.fullmatch(r"\d+", label):
                    converted.append("at=%s" % label)
                else:
                    raise Bad("%s: unknown label %s" % (where, word[3:]))
            else:
                converted.append(word)
        packed.append((opcode << 44) | parse_fields(layout, converted, where))
    out = []
    for i in range(0, len(packed), 2):
        a, b = packed[i], packed[i + 1]
        out += [a & 0xFFFFFFFF, ((a >> 32) & 0xFFFF) | ((b & 0xFFFF) << 16), (b >> 16) & 0xFFFFFFFF]
    for value in instructions:
        out += [value & 0xFFFFFFFF, (value >> 32) & 0xFFFFFFFF, value >> 64]
    return out


def read_hex(path):
    text = sys.stdin.read() if path in (None, "-") else open(path).read()
    words = []
    for number, line in enumerate(text.splitlines(), 1):
        for token in line.split("#", 1)[0].split():
            try:
                words.append(int(token, 16))
            except ValueError:
                raise Bad("line %d: %r is not a hex word" % (number, token))
            if words[-1] >> 32:
                raise Bad("line %d: %r is wider than 32 bits" % (number, token))
    return words


def extract(words):
    """The shaders a PM4 stream loads with IM_LOAD_IMMEDIATE: (kind, microcode)."""
    out, i = [], 0
    while i < len(words):
        header = words[i]
        if header >> 30 == 2:
            i += 1
            continue
        count = ((header >> 16) & 0x3FFF) + 1
        body = words[i + 1:i + 1 + count]
        if header >> 30 == 3 and (header >> 8) & 0xFF == 43 and len(body) > 2:
            out.append((body[0], body[2:]))
        i += 1 + count
    return out


# ---- Self test ----

# Our field names against freedreno's, in the same order: (layout, structure, names).
HEADER = [
    ("ALU", "instr_alu_t", "vector_dest vector_dest_rel low_precision_16b_fp scalar_dest scalar_dest_rel export_data "
     "vector_write_mask scalar_write_mask vector_clamp scalar_clamp scalar_opc src3_swiz src2_swiz src1_swiz "
     "src3_reg_negate src2_reg_negate src1_reg_negate pred_select relative_addr const_1_rel_abs const_0_rel_abs "
     "src3_reg src3_reg_select src3_reg_abs src2_reg src2_reg_select src2_reg_abs src1_reg src1_reg_select "
     "src1_reg_abs vector_opc src3_sel src2_sel src1_sel"),
    ("VFETCH", "instr_fetch_vtx_t", "opc src_reg src_reg_am dst_reg dst_reg_am must_be_one const_index const_index_sel "
     "reserved0 src_swiz dst_swiz format_comp_all num_format_all signed_rf_mode_all reserved1 format reserved2 "
     "exp_adjust_all reserved3 pred_select stride offset reserved4 reserved5 pred_condition"),
    ("TFETCH", "instr_fetch_tex_t", "opc src_reg src_reg_am dst_reg dst_reg_am fetch_valid_only const_idx tx_coord_denorm "
     "src_swiz dst_swiz mag_filter min_filter mip_filter aniso_filter arbitrary_filter vol_mag_filter vol_min_filter "
     "use_comp_lod use_reg_lod pred_select use_reg_gradients sample_location lod_bias unused offset_x offset_y "
     "offset_z pred_condition"),
    ("CF_EXEC", "instr_cf_exec_t", "address reserved0 count yeild serialize vc bool_addr condition address_mode"),
    ("CF_LOOP", "instr_cf_loop_t", "address reserved0 loop_id reserved1 address_mode"),
    ("CF_JMP", "instr_cf_jmp_call_t", "address reserved0 force_call predicated_jmp reserved1 direction bool_addr condition "
     "address_mode"),
    ("CF_ALLOC", "instr_cf_alloc_t", "size reserved0 no_serial buffer_select alloc_mode"),
]
# What each of our names stands for; two names that are swapped would show here.
MEANING = {"dst": "dst_reg", "src": "src_reg", "const": ("const_index", "const_idx"), "at": "address", "target": "address",
           "vector_dest": "vector_dest", "scalar_dest": "scalar_dest", "format": "format", "stride": "stride",
           "offset": "offset", "buffer": "buffer_select", "count": "count", "serialize": "serialize", "size": "size",
           "loop": "loop_id", "opcode": "opc", "src1_reg": "src1_reg", "src2_reg": "src2_reg", "src3_reg": "src3_reg",
           "src1_swiz": "src1_swiz", "src2_swiz": "src2_swiz", "src3_swiz": "src3_swiz", "vector_op": "vector_opc",
           "scalar_op": "scalar_opc", "vector_mask": "vector_write_mask", "scalar_mask": "scalar_write_mask",
           "export": "export_data", "bool": "bool_addr", "vector_clamp": "vector_clamp", "scalar_clamp": "scalar_clamp",
           "lod_bias": "lod_bias", "mag_filter": "mag_filter", "min_filter": "min_filter", "mip_filter": "mip_filter",
           "aniso_filter": "aniso_filter", "must_be_one": "must_be_one", "src_swiz": "src_swiz", "dst_swiz": "dst_swiz"}


def check_header():
    """The layouts against freedreno's bit fields: positions, widths and the names in order."""
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "XenonCoreGraphics", "src", "instr-a2xx.h")
    text = open(path, encoding="latin-1").read()
    problems = []
    for name, structure, expected in HEADER:
        layout = globals()[name]
        body = re.search(r"typedef (?:struct|union) PACKED \{((?:(?!typedef).)*?)\} %s;" % structure, text, re.S).group(1)
        fields, offset = [], 0
        for member, width in re.findall(r"(\w+)\s+:\s*(\d+);", body):
            fields.append((member, offset, int(width)))
            offset += int(width)
        if name.startswith("CF"):
            fields = [f for f in fields if f[0] != "opc"]
        if [f[0] for f in fields] != expected.split() or len(fields) != len(layout):
            problems.append("%s: field names differ from %s" % (name, structure))
            continue
        for (ours, at, width), (theirs, at2, width2) in zip(layout, fields):
            if (at, width) != (at2, width2):
                problems.append("%s.%s at %d+%d, %s at %d+%d" % (name, ours, at, width, theirs, at2, width2))
            meant = MEANING.get(ours)
            if meant is not None and theirs != meant and theirs not in (meant if isinstance(meant, tuple) else ()):
                problems.append("%s.%s stands for %s" % (name, ours, theirs))
    return problems

LIBRARY = {
    "display_vs": ("000D2003 00001000 C2000000 00001005 00001000 C4000000 00001006 00002000 00000000 "
                   "0B482000 00253B48 00000002 01481000 40393A88 00000003 140F803E 00000000 E2010100 "
                   "140F8000 00000000 E2020200"),
    "texture_ps": ("00031002 00001000 C4000000 00001003 00002000 00000000 10000001 1FFFF688 00000000 "
                   "140F8000 00000000 E2000000"),
    "texture_explicit_ps": ("00031002 00001000 C4000000 00001003 00002000 00000000 10000001 1FFFF688 00004000 "
                            "140F8000 00000000 E2000000"),
    "vertex_color_vs": ("30052003 00001200 C2000000 00001005 00001200 C4000000 00001006 00002200 00000000 "
                        "01481000 00262688 00000008 01482000 00262688 00000408 C80F803E 00000000 C2010100 "
                        "C80F8000 00000000 C2020200"),
    "vertex_color_ps": "00000000 1001C400 22000000 C80F8000 00000000 C2000000",
}


def selftest():
    import random
    check_layouts()
    failures = ["header: " + p for p in check_header()]
    rng = random.Random(1)

    def expect(condition, what):
        if not condition:
            failures.append(what)
    for name, text in LIBRARY.items():
        words = [int(w, 16) for w in text.split()]
        expect(assemble(disassemble(words)) == words, "library shader %s" % name)
    lines = disassemble([int(w, 16) for w in LIBRARY["vertex_color_vs"].split()])
    vertex = [line for line in lines if line.strip().startswith("vfetch")]
    expect(len(vertex) == 2 and all("const=20" in line and "format=38" in line and "stride=8" in line for line in vertex) and
           "offset" not in vertex[0] and "offset=4" in vertex[1], "vertex fetches: constant 60, float4, stride 8, offsets 0 and 4")
    expect([line.split()[1] for line in lines if line.startswith("cf")] == ["exec", "alloc", "exec", "alloc", "exec_end", "nop"],
           "control flow of the vertex-colour shader")
    for kind, layout in (("alu", ALU), ("vfetch", VFETCH), ("tfetch", TFETCH)):
        for _ in range(50000):
            value = rng.getrandbits(96)
            if kind == "vfetch":
                value &= ~31
            elif kind == "tfetch" and value & 31 == 0:
                value |= 1
            back = parse_fields(layout, fields_text(layout, value), "x")
            if back != value:
                failures.append("%s %024x" % (kind, value))
                break
    for _ in range(20000):
        count = rng.randint(1, 6)
        program = [(rng.choice([0, 12, 15]), rng.getrandbits(44)) for _ in range(rng.randint(0, 5))]
        program = [(o, b & ~(3 << 41) | (1 << 41)) if o == 12 else (o, b) for o, b in program]
        slots = (len(program) + 2) // 2
        body = slots | (count << 12) | (rng.getrandbits(12) << 16) | (rng.getrandbits(15) << 28)
        program.append((2, body & ((1 << 44) - 1)))
        if len(program) % 2:
            program.append((0, rng.getrandbits(44)))
        words = []
        for i in range(0, len(program), 2):
            a, b = (program[i][0] << 44) | program[i][1], (program[i + 1][0] << 44) | program[i + 1][1]
            words += [a & 0xFFFFFFFF, (a >> 32) & 0xFFFF | (b & 0xFFFF) << 16, (b >> 16) & 0xFFFFFFFF]
        for k in range(count):
            fetch = (body >> (16 + 2 * k)) & 1
            value = rng.getrandbits(96)
            words += [value & 0xFFFFFFFF, (value >> 32) & 0xFFFFFFFF, value >> 64]
            del fetch
        try:
            same = assemble(disassemble(words)) == words
        except Bad as error:
            same = False
            failures.append(str(error))
        if not same:
            failures.append("random program")
            break
    good = disassemble([int(w, 16) for w in LIBRARY["vertex_color_ps"].split()])
    for text, what in (("alu nonsense=1", "unknown field"), ("alu vector_dest=64", "value out of range"),
                       ("frob x=1", "unknown instruction"), ("alu vector_dest=1 vector_dest=2", "field twice"),
                       ("cf exec_end at=Lzz count=1", "unknown label"), ("alu vector_op=nosuch", "unknown operation"),
                       ("alu vector_dest", "no value"), ("cf frobnicate", "unknown CF instruction")):
        try:
            assemble([text] + good if text.startswith("cf") else good + [text])
            failures.append("accepted: " + what)
        except Bad as error:
            expect("line" in str(error), what + " names its line")
    # A bad line must be the only problem: the good program around it assembles.
    expect(assemble(good) == [int(w, 16) for w in LIBRARY["vertex_color_ps"].split()], "good program alone")
    # More than 256 control flow slots: an exec at address 300.
    long = [0, 0, 0] * 300
    long[0], long[1], long[2] = 300 | (1 << 12), 2 << 12, 0
    lines = disassemble(long + [0] * 3)
    expect(len([line for line in lines if line.startswith("cf")]) == 600, "an exec address above 255")
    expect(assemble(lines) == long + [0] * 3, "a program with 300 control flow slots")
    try:
        assemble(["alu vector_dest=1"])
        failures.append("accepted: no end")
    except Bad:
        pass
    try:
        assemble(good[:2] + ["L1:", "L1:"] + good[2:])
        failures.append("accepted: label twice")
    except Bad:
        pass
    for bad in ([], [1], [1, 2]):
        try:
            disassemble(bad)
            failures.append("accepted: %d words" % len(bad))
        except Bad:
            pass
    print("xenos-shader selftest: %s (%d failures)" % ("FAIL" if failures else "PASS", len(failures)))
    for failure in failures[:10]:
        print("  " + failure)
    return 1 if failures else 0


def main(argv):
    try:
        if argv[:1] == ["--selftest"]:
            return selftest()
        if argv[:1] == ["dis"]:
            rest = [a for a in argv[1:] if a not in ("--kind", "vs", "ps")]
            print("\n".join(disassemble(read_hex(rest[0] if rest else None))))
        elif argv[:1] == ["asm"]:
            text = (sys.stdin.read() if len(argv) < 2 else open(argv[1]).read()).splitlines()
            words = assemble(text)
            print("\n".join(" ".join("%08x" % w for w in words[i:i + 3]) for i in range(0, len(words), 3)))
        elif argv[:1] == ["extract"] and len(argv) == 2:
            for n, (kind, words) in enumerate(extract(read_hex(argv[1]))):
                print("; shader %d, %s, %d words" % (n, {0: "vertex", 1: "pixel"}.get(kind, "kind %d" % kind), len(words)))
                print("\n".join(disassemble(words)))
        else:
            print(__doc__)
            return 2
    except Bad as error:
        print("xenos-shader: %s" % error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
