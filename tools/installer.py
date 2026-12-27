"""Build an all-users installer from a verified portable release."""
import os, re, shutil, subprocess, tempfile, zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
version = re.search(r'project\(camelliaMd VERSION ([\d.]+)', (root/'CMakeLists.txt').read_text('utf8'))[1]
arch=os.getenv("CAM_ARCH","x64")
if arch not in ("arm64","x64","x86"): raise SystemExit("Unsupported CAM_ARCH")
name = f"camelliaMd-{version}-windows-{arch}"
compiler = os.getenv('ISCC') or shutil.which('ISCC.exe') or next(
	(p for key in ('ProgramW6432', 'ProgramFiles', 'ProgramFiles(x86)', 'LOCALAPPDATA')
	 for p in (Path(os.environ.get(key, '')) / ('Programs' if key == 'LOCALAPPDATA' else '')).glob('Inno Setup */ISCC.exe')
	 if (p.parent/'Languages/ChineseSimplified.isl').exists()), None)
if not compiler:
	raise SystemExit('Set ISCC to the full path of ISCC.exe with ChineseSimplified.isl')
target = root/'release'/version/f'{name}-setup.exe'
if target.exists():
	raise FileExistsError(target)
source = (root/'src/app_resources.ixx').read_text('utf8')
types = re.findall(r'"([a-z0-9]+)"', re.search(r'suffixes\s*=\s*\{([^}]+)\}', source)[1])
assert 'md' in types and 'markdown' in types
with tempfile.TemporaryDirectory(dir=root/'out') as folder:
	stage = Path(folder)
	with zipfile.ZipFile(root/'release'/version/f'{name}.zip') as archive:
		archive.extractall(stage)
	payload = stage/'camelliaMd'
	assert (payload/'camelliaMd.exe').is_file() and not (payload/'data').exists()
	(payload/'installed.ini').write_text('[Install]\nMode=AllUsers\n', encoding='ascii')
	associations = stage/'extensions.iss'
	with associations.open('w', encoding='utf-8-sig') as f:
		for ext in types:
			f.write(rf'''Root: HKLM; Subkey: "Software\Classes\.{ext}"; Flags: uninsdeletekeyifempty
Root: HKLM; Subkey: "Software\Classes\.{ext}\OpenWithProgids"; ValueName: "camelliaMd.Markdown"; ValueType: string; ValueData: ""; Flags: uninsdeletevalue uninsdeletekeyifempty
Root: HKLM; Subkey: "{{#AppKey}}\SupportedTypes"; ValueName: ".{ext}"; ValueType: string; ValueData: ""
Root: HKLM; Subkey: "{{#Caps}}\FileAssociations"; ValueName: ".{ext}"; ValueType: string; ValueData: "camelliaMd.Markdown"
''')
	subprocess.run([compiler, '-ni', f'/DArch={arch}', f'/DAppVersion={version}', f'/DPayload={payload}',
					f'/DAssociationFile={associations}', root/'tools/setup.iss'], check=True)
	print(target, target.stat().st_size, 'bytes', types)

