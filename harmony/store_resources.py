"""Apply the same launcher resources to generated and signed DevEco projects."""
import json
from pathlib import Path
import re
import sys


def update_strings(root, locale, values):
    path = root / locale / "element/string.json"
    data = json.loads(path.read_text("utf-8-sig")) if path.exists() else {"string": []}
    entries = {item["name"]: item for item in data["string"]}
    for name, value in values.items():
        if name not in entries:
            entries[name] = {"name": name}
            data["string"].append(entries[name])
        entries[name]["value"] = value
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data, ensure_ascii=False, indent=4) + "\n", encoding="utf8")


def sync(project):
    entry = project / "entry/src/main"
    for locale in ("base", "en_US", "zh", "zh_CN"):
        chinese = locale.startswith("zh")
        title = "山茶花MD" if chinese else "camelliaMd"
        description = "编辑和预览 Markdown 文档" if chinese else "Edit and preview Markdown documents"
        reason = "用于检查并粘贴剪贴板中的内容" if chinese else "Check and paste clipboard contents into documents"
        update_strings(project / "AppScope/resources", locale, {"app_name": title})
        update_strings(entry / "resources", locale, {
            "QAbility_label": title, "module_desc": description, "QAbility_desc": description,
            "qt_permission_reason_read_pasteboard": reason,
        })

    # Preserve the Qt template and any DevEco edits, including JSON5 comments.
    manifest = entry / "module.json5"
    source = manifest.read_text("utf8")
    source = re.sub(r'\s*\{\s*"name"\s*:\s*"ohos\.permission\.GET_NETWORK_INFO"\s*\},', "", source)
    source, count = re.subn(r'("ohos\.permission\.READ_PASTEBOARD"[^{}]*"usedScene"\s*:\s*\{[^{}]*"when"\s*:\s*)"(always|inuse)"',
                            r'\1"inuse"', source)
    if count != 1 or "ohos.permission.GET_NETWORK_INFO" in source:
        raise ValueError("Review permissions in the updated Qt module template")
    manifest.write_text(source, encoding="utf8")


if __name__ == "__main__":
    sync(Path(sys.argv[1]))
