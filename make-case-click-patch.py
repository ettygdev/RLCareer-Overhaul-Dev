"""Rewrite the actual Reward Items click handler for an offline film test."""
import re
import sys
from pathlib import Path

path, output = map(Path, sys.argv[1:])
source = path.read_text(encoding="utf-8-sig")
method = re.search(r"final private function handleListClicked\(.*?(\bbody\s+maxstack.*?end ; body)", source, re.S)
if not method:
    raise ValueError("Inventory click handler changed")
lines = [line.strip() for line in method[1].splitlines()]
anchor = lines.index("ofs004f:")
if "checkInternetPrivileges" not in "\n".join(lines[anchor:]):
    raise ValueError("PsyNet dispatch changed")
lines[anchor+1:anchor+1] = """
getlocal0
getproperty QName(PackageNamespace(""),"filterView")
getproperty QName(PackageNamespace(""),"garageSlotTabs")
callproperty QName(PackageNamespace(""),"getActiveProductFilterSlotId"), 0
getlex QName(PackageNamespace("tagame.managers"),"ProductManager")
getproperty QName(PackageNamespace(""),"SLOT_PREMIUM_ITEMS")
ifne nativeCrate
getlex QName(PackageNamespace("tagame.api"),"MenuStack")
pushstring "OverhaulCratePreview:"
getlocal0
getproperty QName(ProtectedNamespace("menus:PremiumInventoryMenu"),"m_currentProductData")
getproperty QName(PackageNamespace(""),"hashId")
convert_s
add
callpropvoid QName(PackageNamespace(""),"ButtonTriggered"), 1
getlocal0
getproperty QName(ProtectedNamespace("menus:PremiumInventoryMenu"),"m_shell")
getproperty QName(Namespace("tagame.core:ITAGameShell"),"screenManager")
pushstring "PremiumContainerMenu"
pushstring ""
pushbyte -1
getlocal0
getproperty QName(ProtectedNamespace("menus:PremiumInventoryMenu"),"m_currentProductData")
getproperty QName(PackageNamespace(""),"hashId")
convert_i
callpropvoid QName(PackageNamespace(""),"openScreen"), 4
returnvoid
nativeCrate:
""".strip().splitlines()
lines[1] = "maxstack 5"
output.write_text("\n".join(lines), encoding="utf-8")
