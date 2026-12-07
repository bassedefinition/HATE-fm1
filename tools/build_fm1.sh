#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PLATFORM_REV="d024ad3837568f5e784272aa34e1bf49aaa053b8"
PLATFORM_DIR="${FM1_CORE_DIR:-$ROOT/build/fm1-core}"
APP_DIR="$ROOT/build/fm1-app"
OUT_DIR="$ROOT/build/fm1-target"
PRODUCT="${HATE_FWSC_PRODUCT:-FM-1_8900001}"
PI32V2_BIN="${PI32V2_BIN:-}"

if ! command -v git >/dev/null 2>&1; then
    echo "git is required" >&2
    exit 1
fi
if [ -z "$PI32V2_BIN" ] && [ -n "${FM1_PI32_TOOLCHAIN:-}" ]; then
    if [ -x "$FM1_PI32_TOOLCHAIN/bin/clang" ]; then
        PI32V2_BIN="$FM1_PI32_TOOLCHAIN/bin"
    fi
fi
if [ -z "$PI32V2_BIN" ] || [ ! -x "$PI32V2_BIN/clang" ] || [ ! -x "$PI32V2_BIN/ld.lld" ]; then
    echo "Set PI32V2_BIN to the pi32v2-llvm release's bin directory (clang + ld.lld)." >&2
    exit 1
fi

mkdir -p "$ROOT/build"
if [ ! -d "$PLATFORM_DIR/.git" ]; then
    git clone --filter=blob:none --no-checkout https://github.com/rgrvmusic/fm1-core.git "$PLATFORM_DIR"
fi
git -C "$PLATFORM_DIR" fetch --depth 1 origin "$PLATFORM_REV"
git -C "$PLATFORM_DIR" checkout --detach "$PLATFORM_REV"

# The vendor script places .ram0_bss on a 4-byte boundary even though the
# PI32v2 LLVM linker reports a 32-byte input alignment requirement.
python3 - "$PLATFORM_DIR/platform/link.ld" <<'PY'
from pathlib import Path
import sys
path = Path(sys.argv[1])
source = path.read_text()
old = ".ram0_bss ALIGN(4) (NOLOAD) :"
new = ".ram0_bss ALIGN(32) (NOLOAD) :"
if old not in source:
    raise SystemExit("expected .ram0_bss linker section declaration was not found")
path.write_text(source.replace(old, new, 1))
PY

# fm1-core expects JieLi's tool names. The PI32V2 LLVM fork emits the same
# target ABI and supplies the PI32V2-aware LLD linker; expose that pair as
# clang/ld without modifying the external platform checkout.
WRAPPER="$ROOT/build/fm1-toolchain"
mkdir -p "$WRAPPER/bin"
cat > "$WRAPPER/bin/clang" <<EOF
#!/usr/bin/env bash
set -euo pipefail
real_clang="$PI32V2_BIN/clang"
args=()
for arg in "\$@"; do
    case "\$arg" in
        -mfprev1|-fallow-pointer-null|-fprefer-gnu-section|-femulated-tls|-cl-single-precision-constant)
            ;;
        *)
            args+=("\$arg")
            ;;
    esac
done
exec "$PI32V2_BIN/clang" "\${args[@]}"
EOF
chmod +x "$WRAPPER/bin/clang"
cat > "$WRAPPER/bin/ld" <<EOF
#!/usr/bin/env bash
set -euo pipefail
args=()
for arg in "\$@"; do
    case "\$arg" in
        -M=*) args+=("-Map=\${arg#-M=}") ;;
        *) args+=("\$arg") ;;
    esac
done
exec "$PI32V2_BIN/ld.lld" "\${args[@]}"
EOF
chmod +x "$WRAPPER/bin/ld"
ln -sf "$PI32V2_BIN/llvm-objcopy" "$WRAPPER/bin/objcopy"
export FM1_PI32_TOOLCHAIN="$WRAPPER"

rm -rf "$APP_DIR"
mkdir -p "$APP_DIR"
for file in hate_core.c hate_core.h hate_ui.c hate_ui.h hate_clips.c hate_clips.h \
            hate_pattern.c hate_pattern.h hate_live.c hate_live.h hate_drum.c hate_drum.h \
            hate_target_dsp.c hate_target_dsp.h hate_target_bass.c hate_target_bass.h \
            hate_target_dx.c hate_target_dx.h hate_target_sampler.c hate_target_sampler.h; do
    cp "$ROOT/src/$file" "$APP_DIR/$file"
done
cp "$ROOT/src/hate_target.c" "$APP_DIR/hate_target.c"

cd "$PLATFORM_DIR"
python3 tools/build.py --app "$APP_DIR" --toolchain "$FM1_PI32_TOOLCHAIN" \
    --output "$OUT_DIR" --product "$PRODUCT" --package --clean
test -s "$OUT_DIR/fm1.fwsc"
python3 "$ROOT/tools/audit_fm1_map.py" "$OUT_DIR/sdk.map" --output "$OUT_DIR/target-audit.txt"
sha256sum "$OUT_DIR/fm1.fwsc"
echo "HATE package ready: $OUT_DIR/fm1.fwsc"
