# PlatformIO: link the precompiled AgriQL core that matches the board.
#
# The Arduino IDE picks src/<build.mcu>[/<fpu>-<float-abi>]/libagriql_edge.a by itself
# (library.properties: precompiled=true). PlatformIO does not, so this script makes the same
# choice from the board manifest and the compiler flags.
import os

Import("env")  # noqa: F821  (provided by PlatformIO / SCons)

LIB_ROOT = Dir(".").srcnode().abspath  # noqa: F821
SRC = os.path.join(LIB_ROOT, "src")


def flag_value(flags, prefix):
    for f in flags:
        f = str(f)
        if f.startswith(prefix):
            return f[len(prefix):]
    return ""


board = env.BoardConfig()
mcu = (board.get("build.mcu", "") or "").lower()
cpu = (board.get("build.cpu", "") or "").lower()
flags = env.Flatten([env.get("CCFLAGS", []), env.get("CFLAGS", []), env.get("LINKFLAGS", [])])
fpu = flag_value(flags, "-mfpu=")
abi = flag_value(flags, "-mfloat-abi=")
march = flag_value(flags, "-march=")

candidates = []
is_riscv = march.startswith("rv32") or "riscv" in str(env.get("CC", "")).lower()
if mcu in ("atmega2560", "atmega1280", "atmega4809"):
    candidates = [mcu]  # AVR: one folder per chip (build.mcu)
elif mcu in ("esp32", "esp32s2", "esp32s3"):
    candidates = []  # Xtensa: not precompiled yet
elif mcu.startswith("esp32"):
    # RISC-V ESP32s: one folder per chip (C2/C3: rv32imc; C5/C6/C61/H2: rv32imac;
    # P4/S31: rv32imafc with the single-float ABI).
    candidates = [mcu]
elif is_riscv and march.startswith("rv32imafc"):
    candidates = ["esp32p4"]  # same ISA and ABI (ilp32f) as the P4 build
elif is_riscv:
    candidates = ["rv32imac"]  # RP2350 Hazard3 and other RV32IMAC cores (ilp32)
elif cpu:
    if fpu and abi:
        candidates.append("%s/%s-%s" % (cpu, fpu, abi))
    if abi == "softfp" or not abi:
        # soft-float library links with softfp and with no-FPU code
        if cpu == "cortex-m4":
            candidates.append("cortex-m4/fpv4-sp-d16-softfp")
        if cpu == "cortex-m7":
            candidates.append("cortex-m7/fpv5-d16-softfp")
        if cpu == "cortex-m33":
            candidates.append("cortex-m33/fpv5-sp-d16-softfp")
    if abi == "hard":
        hard = {"cortex-m4": "cortex-m4/fpv4-sp-d16-hard",
                "cortex-m7": "cortex-m7/fpv5-d16-hard",
                "cortex-m33": "cortex-m33/fpv5-sp-d16-hard"}
        if cpu in hard:
            candidates.append(hard[cpu])
    candidates.append(cpu)

chosen = next((c for c in candidates
               if os.path.isfile(os.path.join(SRC, c, "libagriql_edge.a"))), None)
if chosen is None:
    print("AgriQLEdge: no precompiled core for this board (mcu=%r cpu=%r fpu=%r abi=%r). "
          "Supported: Cortex-M0+/M3/M4/M7/M33, ESP32-C2/C3/C5/C6/C61/H2/P4, RP2350 RISC-V." % (mcu, cpu, fpu, abi))
    env.Exit(1)

env.Append(LIBPATH=[os.path.join(SRC, chosen)], LIBS=["agriql_edge"])
print("AgriQLEdge: linking precompiled core src/%s" % chosen)
