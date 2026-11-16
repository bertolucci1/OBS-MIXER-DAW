import shutil
import os

src = r"F:\nuevo obs\build\Release\obs-daw-workspace.dll"
targets = [
    r"C:\ProgramData\obs-studio\plugins\obs-daw-workspace\obs-daw-workspace.dll",
    r"C:\ProgramData\obs-studio\plugins\obs-daw-workspace\bin\64bit\obs-daw-workspace.dll",
    r"C:\Users\Eliasc\AppData\Roaming\obs-studio\plugins\obs-daw-workspace\obs-daw-workspace.dll",
    r"C:\Users\Eliasc\AppData\Roaming\obs-studio\plugins\obs-daw-workspace\bin\64bit\obs-daw-workspace.dll"
]

print(f"Source: {src} ({os.path.getsize(src)} bytes)")
for t in targets:
    os.makedirs(os.path.dirname(t), exist_ok=True)
    shutil.copy2(src, t)
    print(f"Deployed -> {t} ({os.path.getsize(t)} bytes)")
