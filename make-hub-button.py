from pathlib import Path
import re

for source in Path(".movie").rglob("RootMenu.pcode"):
    original = source.read_text(encoding="utf-8-sig")
    method = re.search(r"override protected function generateControls\(\).*?(\bbody\s+maxstack.*?end ; body)", original, re.S)
    if not method:
        raise ValueError(f"Root menu builder missing in {source}")
    lines = [line.strip() for line in method[1].splitlines()]
    anchor = next(i for i, line in enumerate(lines) if line.startswith("getproperty") and '"m_quitButton"' in line)
    if 'callpropvoid QName(PackageNamespace(""),"validateNow"), 0' != lines[anchor + 1]:
        raise ValueError(f"Unexpected Quit control in {source}")
    commands = '''
findpropstrict QName(ProtectedNamespace("tagame.menus:BranchingMenu"),"createControl")
pushstring "label"
pushstring "SWITCH TO HUB"
pushstring "name"
pushstring "OverhaulSwitchToHub"
newobject 2
getlex QName(PackageNamespace("tagame.api"),"MenuStack")
getproperty QName(PackageNamespace(""),"ButtonTriggered")
pushstring "OverhaulSwitchToHub"
newarray 1
callproperty QName(ProtectedNamespace("tagame.menus:BranchingMenu"),"createControl"), 3
callpropvoid QName(PackageNamespace(""),"validateNow"), 0
getlex QName(PackageNamespace("tagame.api"),"MenuStack")
pushstring "OverhaulSwitchToHubReady"
callpropvoid QName(PackageNamespace(""),"ButtonTriggered"), 1
'''
    lines[anchor+2:anchor+2] = commands.strip().splitlines()
    (source.parents[2]/"generateControls.pcode").write_text("\n".join(lines), encoding="utf-8")
