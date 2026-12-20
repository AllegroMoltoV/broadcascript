param([string]$Root, [string]$ObsZip, [string]$PluginZip, [string]$FFmpeg, [string]$Language = 'en-US')
$ErrorActionPreference = 'Stop'
if ((Get-FileHash $ObsZip).Hash -ne '18a68c325adbda6f6082d5281021a8d1e35a6432842800618e8690b71925c107') { throw 'OBS checksum' }
New-Item -ItemType Directory $Root | Out-Null
Expand-Archive $ObsZip "$Root/obs"
Expand-Archive $PluginZip "$Root/obs/plugins"
New-Item -ItemType Directory "$Root/obs/plugins/bc-integration" | Out-Null
Copy-Item build_x64/Release/bc-integration.dll "$Root/obs/plugins/bc-integration/"
New-Item "$Root/obs/portable_mode.txt" | Out-Null
$config = "$Root/obs/config/obs-studio"
New-Item -ItemType Directory "$config/basic/profiles/Test","$config/basic/scenes" | Out-Null
@"
[General]
LastVersion=553648131
EnableAutoUpdates=false
"@ | Set-Content "$config/global.ini" -Encoding utf8
@"
[General]
FirstRun=true
Language=$Language
[Basic]
Profile=Test
ProfileDir=Test
SceneCollection=Test
SceneCollectionFile=Test.json
"@ | Set-Content "$config/user.ini" -Encoding utf8
@"
[General]
Name=Test
[Video]
BaseCX=1280
BaseCY=720
OutputCX=1280
OutputCY=720
FPSCommon=30
[SimpleOutput]
FilePath=$($Root.Replace('\','/'))
RecFormat2=mkv
RecQuality=Small
RecEncoder=x264
"@ | Set-Content "$config/basic/profiles/Test/basic.ini" -Encoding utf8
'{"name":"Test","current_scene":"Stage","current_program_scene":"Stage","sources":[{"name":"Stage","id":"scene","settings":{"items":[]}}]}' | Set-Content "$config/basic/scenes/Test.json" -Encoding utf8
$env:BROADCA_TEST = "$Root/project"
$env:BROADCA_CASE = 'record'
$env:BROADCA_LANGUAGE = $Language
python tests/recording.py $FFmpeg $env:BROADCA_TEST prepare
if ($LASTEXITCODE) { throw 'Media generation failed' }
