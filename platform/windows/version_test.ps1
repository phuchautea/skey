# Read the linked PE resources through Windows, independent of the RC sources.
param([string]$Expected, [string]$Companion, [string]$Tsf)
$ErrorActionPreference = 'Stop'
foreach ($path in $Companion, $Tsf) {
    $file = Get-Item -LiteralPath $path
    $info = $file.VersionInfo
    if ($info.ProductName -cne 'SKey' -or $info.OriginalFilename -ine $file.Name -or
        $info.FileVersion -cne $Expected -or $info.ProductVersion -cne $Expected -or
        $info.FileVersionRaw -ne [version]"$Expected.0" -or
        $info.ProductVersionRaw -ne [version]"$Expected.0") {
        throw "Expected SKey $Expected file and product versions in $path; got '$($info.FileVersion)' / '$($info.ProductVersion)'"
    }
}
