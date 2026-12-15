# Generates the S4udiRoot themes (Pink Neon + Pure Black) from the Dark theme.
# Run from the repository root: powershell -ExecutionPolicy Bypass -File tools\create-extra-themes.ps1

$ErrorActionPreference = 'Stop'
$themesRoot = Join-Path $PSScriptRoot '..\bin\themes'
$darkDir = Join-Path $themesRoot 'Dark'
if (-not (Test-Path $darkDir)) { throw "Dark theme not found at $darkDir" }

$pinkMap = @{
    '#000000' = '#000000'; '#111111' = '#0B0609'; '#212121' = '#160B11'; '#222222' = '#180C13'
    '#282828' = '#1C0E15'; '#2A2B2F' = '#22101A'; '#2C2C38' = '#2A1421'; '#313131' = '#24111B'
    '#383838' = '#2A1620'; '#414141' = '#351C29'; '#424242' = '#361D2A'; '#454545' = '#3A1F2D'
    '#4A4A4A' = '#402334'; '#515151' = '#472739'; '#58595A' = '#4D2A3E'; '#5F5F5F' = '#523048'
    '#646464' = '#58344D'; '#717171' = '#6E4160'; '#787876' = '#76475F'; '#808080' = '#8A5570'
    '#878787' = '#915C76'; '#909090' = '#A36A88'; '#A0A0A0' = '#C08AA4'; '#A8A8A8' = '#CBA0B7'
    '#C0C0C0' = '#DDBBD0'; '#C8C8C8' = '#E3C4D7'; '#E0E0E0' = '#FFE9F3'; '#F0F0F0' = '#FFF3F8'
    '#FFFFFF' = '#FFFFFF'
    '#89A2F6' = '#FF4FA3'; '#B794F6' = '#FF7FC2'; '#F55F86' = '#FF2E88'; '#F88478' = '#FF9DCB'
    '#EF5350' = '#FF3B5C'; '#B3F575' = '#7BFFD0'; '#93EE62' = '#FF5FB0'; '#A6F93E' = '#FF8AC4'
    '#E1EA76' = '#FFD166'; '#E6E976' = '#FFD166'; '#969600' = '#C79A2E'; '#828229' = '#A97F1F'
    '#AA0000' = '#D81B60'; '#AA3A38' = '#C2185B'; '#C54441' = '#D81B60'; '#913230' = '#8E2A4E'
    '#C24000' = '#C2185B'; '#5C4A00' = '#6A2547'; '#88B857' = '#FF6EC7'; '#008000' = '#C2185B'
    '#00DD00' = '#FF4FA3'; '#00FF00' = '#FF4FA3'; '#0000FF' = '#4FA3FF'; '#000080' = '#7F4FFF'
    '#FF0000' = '#FF2D55'; '#DD0000' = '#FF2D55'; '#C60000' = '#FF2D55'; '#FFFF00' = '#FFD166'
}

$blackMap = @{
    '#111111' = '#000000'; '#212121' = '#000000'; '#222222' = '#050505'; '#282828' = '#080808'
    '#2A2B2F' = '#0B0B0F'; '#2C2C38' = '#101018'; '#313131' = '#0A0A0A'; '#383838' = '#101010'
    '#414141' = '#161616'; '#424242' = '#171717'; '#454545' = '#1A1A1A'; '#4A4A4A' = '#1E1E1E'
    '#515151' = '#222222'; '#58595A' = '#262626'; '#5F5F5F' = '#303030'; '#646464' = '#343434'
    '#717171' = '#404040'; '#787876' = '#474747'; '#808080' = '#7A7A7A'; '#878787' = '#8A8A8A'
    '#909090' = '#9A9A9A'; '#A0A0A0' = '#ABABAB'; '#A8A8A8' = '#B3B3B3'; '#C0C0C0' = '#D0D0D0'
    '#C8C8C8' = '#D8D8D8'; '#E0E0E0' = '#F2F2F2'; '#F0F0F0' = '#FAFAFA'; '#FFFFFF' = '#FFFFFF'
}

function New-ExtraTheme
{
    param(
        [string]$Name,
        [hashtable]$ColorMap,
        [string]$IconComment
    )

    $targetDir = Join-Path $themesRoot $Name
    if (Test-Path $targetDir) { Remove-Item $targetDir -Recurse -Force }
    Copy-Item $darkDir $targetDir -Recurse

    foreach ($file in @('style.css', 'style.ini'))
    {
        $path = Join-Path $targetDir $file
        $text = [IO.File]::ReadAllText($path)
        $text = [regex]::Replace($text, '#[0-9A-Fa-f]{6}', {
            param($m)
            $key = $m.Value.ToUpper()
            if ($ColorMap.ContainsKey($key)) { $ColorMap[$key] } else { $m.Value }
        })
        [IO.File]::WriteAllText($path, $text, [Text.UTF8Encoding]::new($false))
    }

    $indexPath = Join-Path $targetDir 'index.theme'
    if (Test-Path $indexPath)
    {
        $text = [IO.File]::ReadAllText($indexPath)
        $text = [regex]::Replace($text, '(?m)^Name=.*$', "Name=$Name")
        $text = [regex]::Replace($text, '(?m)^Comment=.*$', "Comment=$IconComment")
        [IO.File]::WriteAllText($indexPath, $text, [Text.UTF8Encoding]::new($false))
    }

    Write-Output "Created theme: $Name"
}

New-ExtraTheme -Name 'Pink Neon' -ColorMap $pinkMap -IconComment 'Pink Neon icon theme (S4udiRoot)'
New-ExtraTheme -Name 'Pure Black' -ColorMap $blackMap -IconComment 'Pure Black icon theme (S4udiRoot)'
