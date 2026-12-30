param([switch]$VerifyOnly)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$dir = Join-Path $PSScriptRoot 'face_models'
$models = @(
    @{Name='face_detection_yunet_2023mar.onnx'; Url='https://media.githubusercontent.com/media/opencv/opencv_zoo/main/models/face_detection_yunet/face_detection_yunet_2023mar.onnx'; SHA256='8F2383E4DD3CFBB4553EA8718107FC0423210DC964F9F4280604804ED2552FA4'},
    @{Name='face_recognition_sface_2021dec.onnx'; Url='https://media.githubusercontent.com/media/opencv/opencv_zoo/main/models/face_recognition_sface/face_recognition_sface_2021dec.onnx'; SHA256='0BA9FBFA01B5270C96627C4EF784DA859931E02F04419C829E83484087C34E79'}
)
function Test-ModelHash($Path, $Expected) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { return $false }
    $actual = (Get-FileHash -Algorithm SHA256 -LiteralPath $Path).Hash
    Write-Host "[SHA256] $actual  $Path"
    return ($actual -eq $Expected)
}
try {
    if (-not $VerifyOnly) { New-Item -ItemType Directory -Force -Path $dir | Out-Null }
    foreach ($m in $models) {
        $dest = Join-Path $dir $m.Name
        if (Test-ModelHash $dest $m.SHA256) {
            Write-Host "[PASS] Reusing verified $($m.Name)"
            continue
        }
        if ($VerifyOnly) { throw "Missing or SHA256 mismatch: $($m.Name). Run Install_Face_Tracking.cmd or copy the verified model into face_models." }
        $tmp = "$dest.download"
        try {
            Write-Host "[DOWNLOAD] $($m.Name)"
            Invoke-WebRequest -UseBasicParsing -Uri $m.Url -OutFile $tmp
            if (-not (Test-ModelHash $tmp $m.SHA256)) {
                throw "SHA256 mismatch: $($m.Name). Existing file left unchanged."
            }
            Move-Item -LiteralPath $tmp -Destination $dest -Force
            Write-Host "[PASS] Verified and saved $($m.Name)"
        } finally {
            if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Force }
        }
    }
    Write-Host '[PASS] Both model SHA256 hashes verified.'
    exit 0
} catch {
    Write-Host "[ERROR] $($_.Exception.Message)"
    exit 1
}
