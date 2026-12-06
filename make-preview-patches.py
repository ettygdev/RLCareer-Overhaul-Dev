"""Build the methods for the marked career crate view from local Scaleform p-code."""
import re
import sys
from pathlib import Path

source, output = map(Path, sys.argv[1:])
screen = (source / "PremiumContainerMenuScreen.pcode").read_text(encoding="utf-8-sig")
menu = (source / "menus/PreviewListMenu.pcode").read_text(encoding="utf-8-sig")


def edit(text, method, rewrite):
    match = re.search(r"function " + method + r"\(.*?(\bbody\s+maxstack.*?end ; body)", text, re.S)
    if not match:
        raise ValueError(f"Missing {method}")
    lines = [line.strip() for line in match[1].splitlines()]
    rewrite(lines)
    (output / f"{method}.pcode").write_text("\n".join(lines), encoding="utf-8")


def local_screen(lines):
    target = lines.index('getproperty QName(PackageNamespace(""),"PREVIEW_LIST")')
    end = lines.index('callpropvoid QName(PackageNamespace(""),"setContainer"), 1', target)
    assert 'callproperty QName(PackageNamespace(""),"int"), 1' == lines[end-1]
    lines[end:end+1] = ['pushtrue', 'callpropvoid QName(PackageNamespace(""),"setContainer"), 2']


def local_count(lines):
    marker = 'getlex QName(ProtectedNamespace("menus:BasePreviewListMenu"),"m_bDelayRefreshProducts")'
    position = lines.index('initproperty QName(ProtectedNamespace("menus:PreviewListMenu"),"m_playerOwnsUnlockedCrate")') + 1
    lines[position:position] = [marker] + """
iffalse originalButton
getlocal0
pushtrue
initproperty QName(ProtectedNamespace("menus:PreviewListMenu"),"m_isUnlockedCrate")
getlocal0
pushtrue
initproperty QName(ProtectedNamespace("menus:PreviewListMenu"),"m_playerOwnsUnlockedCrate")
getlocal0
pushbyte 1
initproperty QName(ProtectedNamespace("menus:PreviewListMenu"),"m_containerCount")
getlex QName(PackageNamespace(""),"containerInfoContainer")
getproperty QName(PackageNamespace(""),"openButton")
dup
iffalse noLocalButton
pushtrue
setproperty QName(PackageNamespace(""),"visible")
jump originalButton
noLocalButton:
pop
returnvoid
originalButton:
""".strip().splitlines()


def local_open(lines):
    pos = lines.index("ofs000b:") + 1
    lines[pos:pos] = """
getlex QName(ProtectedNamespace("menus:BasePreviewListMenu"),"m_bDelayRefreshProducts")
iffalse originalOpen
getlex QName(ProtectedNamespace("menus:BasePreviewListMenu"),"m_containerData")
iffalse localDone
getlex QName(PackageNamespace("tagame.api"),"MenuStack")
pushstring "OverhaulCrateOpen:"
getlex QName(ProtectedNamespace("menus:BasePreviewListMenu"),"m_containerData")
getproperty QName(PackageNamespace(""),"hashId")
convert_s
add
callpropvoid QName(PackageNamespace(""),"ButtonTriggered"), 1
localDone:
returnvoid
originalOpen:
""".strip().splitlines()
    lines[1] = "maxstack 3"


edit(screen, "createPreviewView", local_screen)
edit(menu, "updateContainerCount", local_count)
edit(menu, "handleOpenUnlockedCrate", local_open)
