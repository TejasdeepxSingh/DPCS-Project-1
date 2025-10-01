from __future__ import annotations

import ast
import json
import shlex
import subprocess
from pathlib import Path

from behave import given, when, then

ROOT_DIR = Path(__file__).resolve().parents[3]
BUILD_DIR = ROOT_DIR / "build"
CLI_PATH = BUILD_DIR / "json_helper_cli.exe"
TMP_DIR = ROOT_DIR / "tests" / "tmp"


def ensure_tmp_dir() -> Path:
    TMP_DIR.mkdir(parents=True, exist_ok=True)
    return TMP_DIR


def get_named_files(context):
    if not hasattr(context, "named_files"):
        context.named_files = {}
    return context.named_files


def reset_json_cache(context):
    if hasattr(context, "json_output"):
        delattr(context, "json_output")


def get_json_output(context):
    if not hasattr(context, "json_output"):
        context.json_output = json.loads(context.last_result.stdout)
    return context.json_output


@given("the test CLI binary has been built")
def step_cli_built(context):
    if not CLI_PATH.exists():
        raise AssertionError(f"Test CLI not found at {CLI_PATH}. Build the project before running tests.")
    context.cli_path = CLI_PATH


def _resolve_arguments(context, arguments: str) -> list[str]:
    files = get_named_files(context)
    raw_args = shlex.split(arguments)
    return [str(files.get(arg, arg)) for arg in raw_args]


def _run_cli(context, arguments: str) -> subprocess.CompletedProcess[str]:
    args = _resolve_arguments(context, arguments)
    command = [str(CLI_PATH), *args]
    result = subprocess.run(
        command,
        capture_output=True,
        text=True,
        cwd=str(ROOT_DIR),
        check=False,
    )
    reset_json_cache(context)
    return result


@when('I run the JSON helper CLI with arguments "{arguments}"')
def step_run_cli(context, arguments):
    context.last_result = _run_cli(context, arguments)


@then("the command should succeed")
def step_command_success(context):
    result: subprocess.CompletedProcess[str] = context.last_result
    if result.returncode != 0:
        raise AssertionError(
            f"Command failed with exit code {result.returncode}\nSTDOUT: {result.stdout}\nSTDERR: {result.stderr}"
        )


@then('the output should contain "{expected}"')
def step_output_contains_text(context, expected):
    result: subprocess.CompletedProcess[str] = context.last_result
    if expected not in result.stdout:
        raise AssertionError(
            f"Expected '{expected}' in stdout but it was missing.\nSTDOUT: {result.stdout}\nSTDERR: {result.stderr}"
        )


@then('the JSON output field "{field}" should equal {expected}')
def step_json_field_equals(context, field, expected):
    result: subprocess.CompletedProcess[str] = context.last_result
    if result.returncode != 0:
        raise AssertionError(
            f"Command failed with exit code {result.returncode} before JSON validation.\nSTDOUT: {result.stdout}\nSTDERR: {result.stderr}"
        )

    data = get_json_output(context)
    if field not in data:
        raise AssertionError(f"Field '{field}' not found in JSON output. Keys: {list(data.keys())}")

    expected_value = ast.literal_eval(expected)
    if data[field] != expected_value:
        raise AssertionError(f"Expected {field}={expected_value}, got {data[field]}")


@then('the output should contain the JSON field "{expected}"')
def step_output_contains_json_field(context, expected):
    step_output_contains_text(context, expected)


@given('a metric sample JSON file named "{filename}" with contents:')
def step_create_metric_file(context, filename):
    tmp_dir = ensure_tmp_dir()
    path = tmp_dir / filename
    path.write_text(context.text.strip() + "\n", encoding="utf-8")
    get_named_files(context)[filename] = path


@given('a settings JSON file named "{filename}" with contents:')
def step_create_settings_file(context, filename):
    tmp_dir = ensure_tmp_dir()
    path = tmp_dir / filename
    path.write_text(context.text.strip() + "\n", encoding="utf-8")
    get_named_files(context)[filename] = path

