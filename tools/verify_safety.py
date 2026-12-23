#!/usr/bin/env python3
"""Check the capability boundary and exercise ownership errors in a real client."""
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCES = ROOT / "src"


def audit():
    # Cover generated sources, examples, comparison templates and package files.
    files = [*SOURCES.glob("*.blood"), *ROOT.glob("*.blood"),
             *(ROOT / "examples").rglob("*.blood"), *(ROOT / "tools").rglob("*.blood.in")]
    files = [p for p in files if p.is_file()]
    forbidden = re.compile(r"\bUnsafe\b|\.(?:from_raw|read_at|write_at)\b")
    public = re.compile(r"^(?:pub fn [^{]+|    pub (?:r#)?\w+: [^\n]*)", re.M)
    raw = re.compile(r"\b(?:Raw[A-Z]\w*|std\.ffi\.(?:Ptr|MutPtr|CStr))\b")
    for path in files:
        text = path.read_text()
        for rule, parts in [(forbidden, [text]), (raw, public.findall(text))]:
            for part in parts:
                match = rule.search(part)
                if match:
                    raise SystemExit(f"{path.relative_to(ROOT)} exposes {match[0]}")
        for body in re.findall(r"^pub extern service \w+ \{([^}]*)\}", text, re.M):
            for line in body.splitlines():
                if re.search(r"\bfn\s", line) and not line.strip().startswith("priv fn "):
                    raise SystemExit(f"Unsealed backend operation in {path}: {line}")
    if re.search(r"^\s*ffi\s*:", (ROOT / "examples/package.blood").read_text(), re.M):
        raise SystemExit("The examples should only grant FFI to the dependency")
    print(f"Audited {len(files)} Blood sources, manifests and test templates", flush=True)


# Each failure must have the intended diagnostic. Syntax errors, missing dependencies,
# or an unrelated library compilation failure must never count as a successful test.
REFUSALS = [
    ("direct foreign operation", "sealed_field_write", "let _ = raylib.Backend.layout(0)"),
    ("forged image dimensions", "sealed_field_write", """
        let image = raylib.gen_image_color(2, 2, raylib.BLUE)
        image.width = 100
    """),
    ("second image release", "use_after_move", """
        let image = raylib.gen_image_color(2, 2, raylib.BLUE)
        raylib.unload_image(move image)
        raylib.unload_image(move image)
    """),
    ("unreleased stream", "linear_not_consumed", """
        let stream = raylib.load_audio_stream(44100, 16, 2)
        let _ = raylib.is_audio_stream_valid(stream)
    """),
    ("texture released while borrowed", "live_view", """
        let owner = raylib.load_texture("x")
        let texture = raylib.texture_view(owner)
        raylib.unload_texture(move owner)
        let _ = raylib.is_texture_valid(texture)
    """),
    ("mesh reused after transfer", "use_after_move", """
        let mesh = raylib.gen_mesh_cube(1.0, 1.0, 1.0)
        let model = raylib.load_model_from_mesh(move mesh)
        raylib.unload_mesh(move mesh)
        raylib.unload_model(move model)
    """),
]


def check_clients():
    with tempfile.TemporaryDirectory(dir=ROOT / "build") as directory:
        work = Path(directory)
        shutil.copytree(SOURCES, work / "src", ignore=shutil.ignore_patterns("*_tests.blood"))
        shutil.copy(ROOT / "package.blood", work)
        shutil.copy(ROOT / "workspace.blood", work)
        (work / "examples/src").mkdir(parents=True)
        shutil.copy(ROOT / "examples/package.blood", work / "examples")
        (work / "build").mkdir()
        shutil.copy(ROOT / "build/libraylib_backend.a", work / "build")
        entry = work / "examples/src/client.blood"

        def client(body):
            entry.write_text("namespace examples\npub fn main() {\n"
                             "    provide { raylib.Backend } {\n        " + body.strip() + "\n    }\n}\n")

        client("""
        let image = raylib.gen_image_color(2, 2, raylib.BLUE)
        assert raylib.color_is_equal(raylib.get_image_color(image, 0, 0), raylib.BLUE)
        raylib.unload_image(move image)
        """)
        subprocess.run(["blood", "run", "examples.main"], cwd=work, check=True)
        for label, reason, body in REFUSALS:
            client(body)
            result = subprocess.run(["blood", "check"], cwd=work, stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True)
            if result.returncode == 0 or f"rejected {reason}" not in result.stdout:
                raise SystemExit(f"Expected {reason} for {label}\n{result.stdout}")
            print(f"Rejected {label}", flush=True)


if __name__ == "__main__":
    audit()
    check_clients()
