"""Compila y ejecuta las regresiones sin placa; artefactos en .pio/tests/native."""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys


ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / ".pio" / "tests" / "native"
SOURCES = [
    ROOT / "test/native/test_base.cpp",
    ROOT / "test/native/test_input.cpp",
    ROOT / "src/lib/utils/utils.cpp",
    ROOT / "src/lib/datetime/datetime.cpp",
    ROOT / "src/input/command/clasifer.cpp",
    ROOT / "src/input/command/evaluator.cpp",
    ROOT / "src/input/command/parser.cpp",
    ROOT / "src/input/serial/serial_if.cpp",
    ROOT / "src/core/event/event_queue.cpp",
    ROOT / "src/core/fsm/machine.cpp",
    ROOT / "src/core/help/command_help.cpp",
    ROOT / "src/core/model/names.cpp",
    ROOT / "src/core/model/event_types.cpp",
    ROOT / "src/modules/led/status_led.cpp",
    ROOT / "src/drivers/led_pwm/led_pwm.cpp",
    ROOT / "src/drivers/output/timed_output.cpp",
    ROOT / "src/drivers/output/pwm_output.cpp",
    ROOT / "src/modules/output/output.cpp",
    ROOT / "src/domains/domain_output.cpp",
    ROOT / "src/modules/sensor/sensor.cpp",
    ROOT / "src/domains/domain_sensor.cpp",
    ROOT / "src/domains/domain_custom.cpp",
    ROOT / "src/config/machine_config.cpp",
    ROOT / "src/modules/ui/splash.cpp",
    ROOT / "src/modules/ui/menu_format.cpp",
    ROOT / "src/modules/ui/scale_page.cpp",
    ROOT / "src/modules/ui/page_format.cpp",
    ROOT / "src/modules/ui/settings_page.cpp",
    ROOT / "src/modules/ui/power_page.cpp",
    ROOT / "src/modules/ui/wifi_page.cpp",
    ROOT / "src/modules/display/display_select.cpp",
    ROOT / "src/domains/domain_splash.cpp",
    ROOT / "src/domains/domain_factory.cpp",
    ROOT / "src/input/recipe/recipe_runner.cpp",
    ROOT / "src/domains/domain_recipe.cpp",
    ROOT / "test/native/support/fake_wifi.cpp",
    ROOT / "src/modules/net/net.cpp",
    ROOT / "src/modules/net/status_report.cpp",
    ROOT / "src/modules/net/console_session.cpp",
    ROOT / "src/domains/domain_wifi.cpp",
    ROOT / "src/modules/counter/counter.cpp",
    ROOT / "src/domains/domain_counter.cpp",
]

# La persistencia real va en un ejecutable aparte: test_base simula
# machine_config_* y aquí se prueba la implementación con una NVS en memoria.
PERSISTENCE_SOURCES = [
    ROOT / "test/native/test_persistence.cpp",
    ROOT / "test/native/support/fake_storage.cpp",
    ROOT / "src/modules/persistence/persistence.cpp",
    ROOT / "src/modules/persistence/persistence_utils.cpp",
    ROOT / "src/config/machine_config.cpp",
    ROOT / "src/lib/crc32/crc32.cpp",
    ROOT / "src/lib/utils/utils.cpp",
]

# La consola real (niveles, prompt) y su dominio, sobre el puerto serie simulado.
CONSOLE_SOURCES = [
    ROOT / "test/native/test_console.cpp",
    ROOT / "src/modules/console/console.cpp",
    ROOT / "src/platform/transport/transport.cpp",
    ROOT / "src/domains/domain_console.cpp",
    ROOT / "src/lib/utils/utils.cpp",
]

# Núcleo de cálculo de la balanza: C++ puro, sin Arduino ni dobles.
WEIGH_SOURCES = [
    ROOT / "test/native/test_weigh_core.cpp",
    ROOT / "src/lib/weigh_core/stability.cpp",
    ROOT / "src/lib/weigh_core/sample_stats.cpp",
    ROOT / "src/lib/weigh_core/count_model.cpp",
    ROOT / "src/lib/weigh_core/sampler.cpp",
    ROOT / "src/lib/weigh_core/session.cpp",
    ROOT / "src/lib/weigh_core/calibration.cpp",
    ROOT / "src/lib/weigh_core/packer.cpp",
    ROOT / "src/lib/weigh_core/bulk.cpp",
    ROOT / "src/modules/ui/count_page.cpp",
    ROOT / "src/modules/ui/page_format.cpp",
    ROOT / "src/modules/ui/bulk_page.cpp",
    ROOT / "src/modules/ui/menu_format.cpp",
    ROOT / "src/drivers/hx711/hx711_protocol.cpp",
]

# Registro de campo: tablas rotativas, registro del muestreo y CSV.
FIELD_LOG_SOURCES = [
    ROOT / "test/native/test_field_log.cpp",
    ROOT / "src/lib/field_log/rotating_log.cpp",
    ROOT / "src/lib/field_log/recorder.cpp",
    ROOT / "src/lib/field_log/csv.cpp",
    ROOT / "src/lib/datetime/datetime.cpp",
    ROOT / "src/lib/weigh_core/sample_stats.cpp",
    ROOT / "src/lib/weigh_core/count_model.cpp",
    ROOT / "src/lib/weigh_core/sampler.cpp",
    ROOT / "src/lib/weigh_core/session.cpp",
    ROOT / "src/lib/weigh_core/packer.cpp",
]

BASE_GROUPS = ["numbers", "ids", "led", "input", "fsm", "clock", "output", "sensor", "ui", "recipe", "wifi", "counter"]


def find_msvc():
    installer = Path(os.environ.get("ProgramFiles(x86)", "C:/Program Files (x86)"))
    vswhere = installer / "Microsoft Visual Studio/Installer/vswhere.exe"
    if not vswhere.is_file():
        return None
    result = subprocess.run(
        [str(vswhere), "-all", "-products", "*", "-requires",
         "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"],
        check=True, capture_output=True, text=True, cwd=ROOT,
    )
    for installation in result.stdout.splitlines():
        vc = Path(installation) / "VC"
        setup = vc / "Auxiliary/Build/vcvars64.bat"
        compilers = sorted((vc / "Tools/MSVC").glob("*/bin/Hostx64/x64/cl.exe"), reverse=True)
        if setup.is_file() and compilers:
            # Cargar solo el entorno del compilador instalado, sin modificar el sistema.
            comspec = os.environ.get("COMSPEC", "cmd.exe")
            command = f'"{comspec}" /d /s /c ""{setup}" >nul && set"'
            environment = subprocess.run(
                command, check=True, capture_output=True, text=True, cwd=ROOT,
            )
            env = os.environ.copy()
            for line in environment.stdout.splitlines():
                key, separator, value = line.partition("=")
                if separator and key:
                    env[key.upper()] = value
            return str(compilers[0]), env
    return None


def build(name, sources, toolchain):
    """Compila un ejecutable de pruebas y devuelve su ruta."""
    compiler, environment = toolchain
    suite_dir = BUILD / name
    suite_dir.mkdir(parents=True, exist_ok=True)
    executable = suite_dir / (f"{name}.exe" if os.name == "nt" else name)
    include_dirs = [ROOT / "test/native/support", ROOT / "src"]
    if Path(compiler).name.lower() == "cl.exe":
        command = [compiler, "/nologo", "/std:c++14", "/EHsc", "/W4",
                   "/D_CRT_SECURE_NO_WARNINGS"]
        command += [f"/I{path}" for path in include_dirs]
        command += [str(path) for path in sources] + [f"/Fe:{executable}"]
    else:
        command = [compiler, "-std=c++11", "-Wall", "-Wextra", "-pedantic",
                   "-Wno-unused-parameter"]
        command += [f"-I{path}" for path in include_dirs]
        command += [str(path) for path in sources] + ["-o", str(executable)]
    subprocess.run(command, check=True, cwd=suite_dir, env=environment)
    return executable


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--group", choices=["all"] + BASE_GROUPS + ["persistence", "console", "weigh", "fieldlog"], default="all")
    args = parser.parse_args()
    BUILD.mkdir(parents=True, exist_ok=True)

    compiler = shutil.which("g++") or shutil.which("clang++")
    if compiler:
        toolchain = (compiler, os.environ.copy())
    else:
        msvc = find_msvc() if os.name == "nt" else None
        if not msvc:
            raise RuntimeError("Se necesita g++, clang++ o Visual C++ Build Tools para las pruebas.")
        toolchain = msvc
    print(f"Compilador: {toolchain[0]}", flush=True)

    suites = []
    if args.group not in ("persistence", "console", "weigh", "fieldlog"):
        suites.append(("test_base", SOURCES, args.group))
    if args.group in ("all", "persistence"):
        suites.append(("test_persistence", PERSISTENCE_SOURCES, "all"))
    if args.group in ("all", "console"):
        suites.append(("test_console", CONSOLE_SOURCES, "all"))
    if args.group in ("all", "weigh"):
        suites.append(("test_weigh_core", WEIGH_SOURCES, "all"))
    if args.group in ("all", "fieldlog"):
        suites.append(("test_field_log", FIELD_LOG_SOURCES, "all"))

    result = 0
    for name, sources, group in suites:
        executable = build(name, sources, toolchain)
        print(f"[{name}]", flush=True)
        code = subprocess.run([str(executable), group], cwd=ROOT, env=toolchain[1]).returncode
        result = result or code
    return result


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        print(f"Error: {error}", file=sys.stderr)
        sys.exit(1)
