Geo Instant Screen Capture v1.5.2 — local FFmpeg dependencies
Double-click Reuse_FFmpeg_Dependencies.cmd in the application root.
Default: reuse an existing validated ffmpeg.exe and ffprobe.exe directory via
ffmpeg-location.txt, with no copying, downloads or global PATH changes.
Optional: Reuse_FFmpeg_Dependencies.cmd --copy "D:\old app\tools"
copies the EXE pair and adjacent DLLs into a separate validated directory here.
You may manually place a matching ffmpeg.exe and ffprobe.exe in tools or tools\bin.
Do not mix DLLs from different FFmpeg builds.
The diagnostic confirmed FFmpeg 7.1.1 at:
D:\Apps\ffmpeg-7.1.1-essentials_build\ffmpeg-7.1.1-essentials_build\bin
