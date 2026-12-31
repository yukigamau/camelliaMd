[CmdletBinding()]
param(
    [ValidateSet('build','sync','project','package','release','test')][string]$Action = 'package',
    [string]$QtDir = 'C:\Qt',
    [string]$QtVersion = '6.12.1',
    [string]$DevEco = 'C:\Program Files\Huawei\DevEco Studio'
)
$ErrorActionPreference = 'Stop'
function Sync-AppVersion([string]$ProjectPath, [string]$BuildPath) {
    Invoke-BuildCommand python @('harmony/store_resources.py', $ProjectPath)
    # Existing DevEco projects keep their AppScope manifest across deployments.
    $metadata = Get-Content -Raw -LiteralPath "$BuildPath/camelliaMd-harmony-deployment-settings.json" | ConvertFrom-Json
    $manifest = Join-Path $ProjectPath 'AppScope/app.json5'
    $source = [IO.File]::ReadAllText($manifest)
    foreach ($key in 'Name','Code') {
        $value = $metadata.("harmonyos-app-version-" + $key.ToLowerInvariant())
        $pattern = '("version' + $key + '"\s*:\s*)("[^"]+"|\d+)'
        if ($null -eq $value -or [regex]::Matches($source, $pattern).Count -ne 1) {
            throw "Cannot sync version$key in $manifest"
        }
        $source = $source -replace $pattern, ('${1}' + ($value | ConvertTo-Json -Compress))
    }
    [IO.File]::WriteAllText($manifest, $source, [Text.UTF8Encoding]::new($false))
}
function Install-SettingsBackHandler([string]$Entry) {
    $pages = Join-Path $Entry 'src/main/ets/pages'
    $utf8 = [Text.UTF8Encoding]::new($false)
    foreach ($name in 'MainWindowNativeNode','SubWindowNativeNode') {
        $file = Join-Path $pages "$name.ets"
        $text = [IO.File]::ReadAllText($file)
        if ($name -eq 'MainWindowNativeNode' -and !$text.Contains('setKeyboardAvoidMode(')) {
            $text = "import { KeyboardAvoidMode } from '@kit.ArkUI';`n" + $text.Replace('  aboutToAppear(): void {',
                "  aboutToAppear(): void {`n    this.getUIContext().setKeyboardAvoidMode(KeyboardAvoidMode.RESIZE);")
            [IO.File]::WriteAllText($file, $text, $utf8)
        }
        if ($text.Contains('return camelliaBack.onBack();')) { continue }
        if ($text.Contains('onBackPress(') -or !$text.Contains('  aboutToAppear(): void {')) {
            throw "Unexpected Qt page template: $file"
        }
        $text = "import camelliaBack from 'libcamelliaBack.so';`n" + $text.Replace('  aboutToAppear(): void {',
            "  onBackPress(): boolean {`n    return camelliaBack.onBack();`n  }`n`n  aboutToAppear(): void {")
        [IO.File]::WriteAllText($file, $text, $utf8)
    }
    # Remove only the old generated font lookup hooks on existing signed projects.
    $ability = "$Entry/src/main/ets/qability/QAbility.ets"
    $source = [IO.File]::ReadAllText($ability)
    if ($source.Contains("import { syncThemeFont } from '../pages/ThemeFont';")) {
        $source = $source -replace "(?m)^import \{ syncThemeFont \} from '\.\./pages/ThemeFont';\r?\n", ''
        $source = $source -replace '(?m)^    syncThemeFont\(\);\r?\n', ''
        [IO.File]::WriteAllText($ability, $source, $utf8)
    }
    Copy-Item -LiteralPath "$root/harmony/PhotoPicker.ets" -Destination "$pages/PhotoPicker.ets" -Force
    if (!$source.Contains('    installPhotoPicker();')) {
        $hook = '    qpa.handleAbilityOnCreate(this, want, launchParam);'
        if (!$source.Contains($hook)) { throw "Unexpected Qt ability template: $ability" }
        $source = "import { installPhotoPicker } from '../pages/PhotoPicker';`n" + $source.Replace($hook, "    installPhotoPicker();`n$hook")
        [IO.File]::WriteAllText($ability, $source, $utf8)
    }
    [IO.File]::WriteAllText("$pages/libcamelliaBack.d.ts",
        "declare module 'libcamelliaBack.so' {`n  export function onBack(): boolean;`n  export function registerPhotoPicker(callback: (request: number) => void): void;`n  export function photoResult(request: number, fd: number): void;`n}`n", $utf8)
}
function Copy-HarmonyLibraries([string]$Directory) {
    foreach ($source in "$build\libcamelliaBack.so","$build\libcamelliaScript.so","$qt\lib\libQt6Qml.so","$build\libcamelliaMd.so") {
        $target = Join-Path $Directory (Split-Path $source -Leaf)
        Copy-Item -LiteralPath $source -Destination $target -Force
        if ((Get-FileHash $target).Hash -ne (Get-FileHash $source).Hash) { throw "Library mismatch: $target" }
    }
}
function Invoke-BuildCommand([string]$File, [string[]]$Arguments) {
    & $File @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$File failed ($LASTEXITCODE)" }
}
$root = Split-Path $PSScriptRoot
$qt = "$QtDir\$QtVersion\harmonyos_arm64_v8a"
$desktop = "$QtDir\$QtVersion\msvc2022_64"
$build = "$root\out\harmony-arm64"
$project = "$build\harmonyos-build"
$variables = 'PATH','JAVA_HOME','DEVECO_SDK_HOME','DEVECO_STUDIO_HOME','OHOS_SDK_ROOT','HVIGOR_USER_HOME','OHPM_HOME','NODE_OPTIONS','OHOS_BASE_SDK_HOME','QT_ROOT'
$previous = @{}
foreach ($key in $variables) { $previous[$key] = [Environment]::GetEnvironmentVariable($key) }
Push-Location $root
try {
    if ($Action -eq 'test') {
        $env:QT_ROOT = $desktop
        Invoke-BuildCommand tools\qt.cmd @('cmake','-S','.','-B','out/mobile-test','-G','Ninja','-DCMAKE_BUILD_TYPE=Release','-DCAMELLIA_MOBILE_TEST=ON')
        Invoke-BuildCommand tools\qt.cmd @('cmake','--build','out/mobile-test','--parallel','4')
        Invoke-BuildCommand tools\qt.cmd @('ctest','--test-dir','out/mobile-test','--output-on-failure')
        return
    }
    $env:DEVECO_STUDIO_HOME = $DevEco
    $env:DEVECO_SDK_HOME = "$DevEco\sdk"
    $env:OHOS_BASE_SDK_HOME = $env:DEVECO_SDK_HOME
    $env:OHOS_SDK_ROOT = "$DevEco\sdk\default\openharmony"
    $env:JAVA_HOME = "$DevEco\jbr"
    # For store signing use the same Hvigor profile as DevEco Studio.
    if ($Action -ne 'release') {
        $env:HVIGOR_USER_HOME = "$build\hvigor-home"
        $env:OHPM_HOME = "$build\ohpm-home"
    }
    $env:PATH = "$QtDir\Tools\CMake_64\bin;$QtDir\Tools\Ninja;$desktop\bin;$DevEco\tools\node;$DevEco\tools\ohpm\bin;$env:JAVA_HOME\bin;$env:PATH"
    $sdk = (Get-Content "$DevEco\sdk\default\sdk-pkg.json" -Raw | ConvertFrom-Json).data
    if ([int]$sdk.apiVersion -lt 22) { throw "HarmonyOS SDK API 22 or later required" }
    $toolchain = "$qt\lib\cmake\Qt6\qt.toolchain.cmake"
    $deploy = "$desktop\bin\harmonydeployqt.exe"
    foreach ($file in $toolchain,$deploy,"$env:OHOS_SDK_ROOT\native\build\cmake\ohos.toolchain.cmake") {
        if (!(Test-Path -LiteralPath $file)) { throw "Missing $file" }
    }
    Invoke-BuildCommand cmake @('-S','.','-B',$build,'-G','Ninja',"-DCMAKE_TOOLCHAIN_FILE=$toolchain",
        "-DQT_HOST_PATH=$desktop","-DOHOS_SDK_ROOT=$env:OHOS_SDK_ROOT",'-DCMAKE_BUILD_TYPE=Release')
    Invoke-BuildCommand cmake @('--build',$build,'--target','camelliaMd','--parallel','4')
    if ($Action -eq 'build') { return }
    if ($Action -in 'sync','release') {
        $dest = "$project\entry\libs\arm64-v8a\libcamelliaMd.so"
        if (!(Test-Path -LiteralPath $dest)) { throw 'Generate the DevEco project first.' }
        Sync-AppVersion $project $build
        Install-SettingsBackHandler "$project\entry"
        Copy-HarmonyLibraries (Split-Path $dest)
        Write-Output "Updated $dest"
        if ($Action -eq 'release') {
            Set-Location $project
            $env:NODE_OPTIONS = '--require="' + $root.Replace('\','/') + '/harmony/hvigor.cjs"'
            Invoke-BuildCommand "$DevEco\tools\node\node.exe" @("$DevEco\tools\hvigor\hvigor\bin\hvigor.js",
                '--mode','project','-p','product=default','-p','buildMode=release','assembleApp','--no-daemon')
            Set-Location $root
            $packs = @(Get-ChildItem "$project\build\outputs\default" -File -Filter '*-signed.app')
            if ($packs.Count -ne 1) { throw 'Expected one signed App Pack. Check the release signing configuration.' }
            Write-Output $packs[0].FullName
        }
        return
    }
    if (Test-Path "$project\build-profile.json5") {
        $profile = Get-Content "$project\build-profile.json5" -Raw
        if ($profile -notmatch '"signingConfigs"\s*:\s*\[\s*\]') {
            if ($Action -ne 'package') { throw "Use sync to update the signed project: $project" }
            $project = "$build\harmonyos-unsigned"
            if ((Test-Path "$project\build-profile.json5") -and
                ((Get-Content "$project\build-profile.json5" -Raw) -notmatch '"signingConfigs"\s*:\s*\[\s*\]')) {
                throw 'Secondary project has signing configuration. Refusing to regenerate.'
            }
        }
    }
    Invoke-BuildCommand $deploy @('--input',"$build\camelliaMd-harmony-deployment-settings.json",'--output',$project,'--no-build')
    $entry = "$project\entry"
    Sync-AppVersion $project $build
    Install-SettingsBackHandler $entry
    Copy-HarmonyLibraries "$entry\libs\arm64-v8a"
    # QJSEngine runs without the QML debugger. Do not ship developer tooling.
    $debuggers = "$entry\libs\arm64-v8a\qmltooling"
    if (Test-Path -LiteralPath $debuggers) {
        Get-ChildItem -LiteralPath $debuggers -File -Filter 'libqmldbg_*.so' | Remove-Item
    }
    $utf8 = [Text.UTF8Encoding]::new($false)
    $profile = "$entry\build-profile.json5"
    [IO.File]::WriteAllText($profile, ([IO.File]::ReadAllText($profile) -replace '"x86_64",',''), $utf8)
    # The stock template advertises receiving images and text from the share sheet.
    # Only register the launcher until the editor handles those Wants.
    $manifest = "$entry\src\main\module.json5"
    $text = [IO.File]::ReadAllText($manifest)
    $text = $text.Replace('"ohos.want.action.sendData",','') -replace '(?s),"*\s*"uris"\s*:\s*\[.*?\]', ''
    [IO.File]::WriteAllText($manifest, $text, $utf8)
    # Keep the Qt application icon on the launch screen as well.
    Copy-Item resource\camellia.png "$entry\src\main\resources\base\media\startIcon.png" -Force
    if ($Action -eq 'project') { Write-Output $project; return }
    Set-Location $project
    # Use the modules bundled in DevEco directly, including in Hvigor worker processes.
    $env:NODE_OPTIONS = '--require="' + $root.Replace('\','/') + '/harmony/hvigor.cjs"'
    Invoke-BuildCommand "$DevEco\tools\node\node.exe" @("$DevEco\tools\hvigor\hvigor\bin\hvigor.js",
        '--mode','module','-p','product=default','-p','module=entry@default','-p','buildMode=release','assembleHap','--no-daemon')
    $hap = "$entry\build\default\outputs\default\entry-default-unsigned.hap"
    Set-Location $root
    Invoke-BuildCommand python @('tools/check_hap.py',$hap)
}
finally {
    Pop-Location
    foreach ($key in $variables) { [Environment]::SetEnvironmentVariable($key,$previous[$key]) }
}
