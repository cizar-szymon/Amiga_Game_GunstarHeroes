"""Zrób plik .uae dla WinUAE (Gunstar Heroes) na podstawie konfiguracji BattleTech.
Woluminy: GUNSTAR: = port/amiga/native/build (gra), GHROM: = private/rom (ROM), GHSND: = private/sounds/amiga
(nagrania), oba tylko do odczytu; WOW: zostaje z wzoru."""
from pathlib import Path

src = Path(r"C:/amiga-dev/winuae/BattleTech_A1200_OS32_net.uae")
dst = Path(r"C:/amiga-dev/winuae/GunstarHeroes_A1200_OS32_net.uae")
root = r"C:\Workprojects\AmigaGAMES\Gunstar Heroes"

out = []
for line in src.read_text(encoding="utf-8", errors="replace").splitlines(keepends=True):
    if line.startswith("config_description="):
        line = "config_description=Gunstar Heroes - A1200 68060 OS3.2 RTG + AmiAgent\n"
    elif line.startswith("filesystem2=rw,BTECH:"):
        line = ("filesystem2=rw,GUNSTAR:Gunstar:" + root + r"\port\amiga\native\build,-128" + "\n"
                + "filesystem2=ro,GHSND:GHSnd:" + root + r"\private\sounds\amiga,-128" + "\n")
    elif line.startswith("filesystem2=ro,BTROM:"):
        line = "filesystem2=ro,GHROM:GHRom:" + root + r"\private\rom,-128" + "\n"
    elif line.startswith("uaehf") and ("BTECH" in line or "BTROM" in line):
        continue
    out.append(line)
dst.write_text("".join(out), encoding="utf-8")
print("Napisano", dst)
for l in out:
    if "filesystem2" in l or "uaehf" in l or "config_description" in l:
        print(" ", l.rstrip())
