# Generates the extra S4udiRoot color themes from the built-in Dark theme.
#
# Every color of bin/themes/Dark (style.css + style.ini) is mapped to a semantic
# role (background levels, text levels, and syntax accents), so each new theme only
# needs a small palette and stays consistent across the disassembly, dump, stack,
# registers, graph and the Qt widgets.
#
# Run from the repository root:  python tools/generate-themes.py
# Re-running overwrites only the themes listed in THEMES below.

import os
import re
import shutil

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "bin", "themes")
DARK = os.path.join(ROOT, "Dark")

# bg0 < bg < bg1 < bg2 < bg3 < border < dim < fg < bright, then syntax accents:
# blue = mnemonics/links, purple = registers/labels, pink = call/jmp/ret,
# orange = values/addresses, green = CIP, yellow = bookmarks/highlight, red = breakpoints
THEMES = {
    # Signature theme of x64dbg Extra: midnight navy, electric violet + cyan.
    "x64dbg Extra": dict(
        bg0="#07080F", bg="#0C0E1A", bg1="#131628", bg2="#1E2340", bg3="#262C4F", border="#3B4372",
        dim="#8E97C2", fg="#E4E8FF", bright="#FFFFFF",
        blue="#00D4FF", purple="#A78BFF", pink="#FF4FD8", orange="#FFB45C", green="#3DFFA8",
        yellow="#FFE45C", red="#FF3D6E"),
    # Modern deep-ocean theme with teal / violet aurora accents.
    "Aurora": dict(
        bg0="#090E1A", bg="#0F1626", bg1="#16203A", bg2="#1F2C4D", bg3="#283863", border="#3A4E85",
        dim="#93A4C8", fg="#E6ECFF", bright="#FFFFFF",
        blue="#5EEAD4", purple="#C084FC", pink="#F472B6", orange="#FDBA74", green="#4ADE80",
        yellow="#FDE68A", red="#FB7185"),
    "Dracula": dict(
        bg0="#1E1F29", bg="#282A36", bg1="#313343", bg2="#44475A", bg3="#4D5066", border="#6272A4",
        dim="#A9AFCF", fg="#F8F8F2", bright="#FFFFFF",
        blue="#8BE9FD", purple="#BD93F9", pink="#FF79C6", orange="#FFB86C", green="#50FA7B",
        yellow="#F1FA8C", red="#FF5555"),
    "Nord": dict(
        bg0="#242933", bg="#2E3440", bg1="#3B4252", bg2="#434C5E", bg3="#4C566A", border="#616E88",
        dim="#9AA5B8", fg="#ECEFF4", bright="#FFFFFF",
        blue="#81A1C1", purple="#B48EAD", pink="#88C0D0", orange="#D08770", green="#A3BE8C",
        yellow="#EBCB8B", red="#BF616A"),
    "Monokai": dict(
        bg0="#1E1F1C", bg="#272822", bg1="#31322B", bg2="#3E3D32", bg3="#49483E", border="#75715E",
        dim="#A59F85", fg="#F8F8F2", bright="#FFFFFF",
        blue="#66D9EF", purple="#AE81FF", pink="#F92672", orange="#FD971F", green="#A6E22E",
        yellow="#E6DB74", red="#F44747"),
    "Gruvbox Dark": dict(
        bg0="#1D2021", bg="#282828", bg1="#32302F", bg2="#3C3836", bg3="#504945", border="#665C54",
        dim="#A89984", fg="#EBDBB2", bright="#FBF1C7",
        blue="#83A598", purple="#D3869B", pink="#FB4934", orange="#FE8019", green="#B8BB26",
        yellow="#FABD2F", red="#E0443A"),
    "Solarized Dark": dict(
        bg0="#00212B", bg="#002B36", bg1="#073642", bg2="#0E4A5A", bg3="#1B5566", border="#586E75",
        dim="#839496", fg="#E4DDC8", bright="#FDF6E3",
        blue="#268BD2", purple="#6C71C4", pink="#D33682", orange="#CB4B16", green="#859900",
        yellow="#B58900", red="#DC322F"),
    "Tokyo Night": dict(
        bg0="#16161E", bg="#1A1B26", bg1="#24283B", bg2="#2F3549", bg3="#3B4261", border="#565F89",
        dim="#9AA5CE", fg="#C0CAF5", bright="#FFFFFF",
        blue="#7AA2F7", purple="#BB9AF7", pink="#F7768E", orange="#FF9E64", green="#9ECE6A",
        yellow="#E0AF68", red="#DB4B4B"),
    "Catppuccin Mocha": dict(
        bg0="#11111B", bg="#1E1E2E", bg1="#2A2B3C", bg2="#313244", bg3="#45475A", border="#6C7086",
        dim="#A6ADC8", fg="#CDD6F4", bright="#FFFFFF",
        blue="#89B4FA", purple="#CBA6F7", pink="#F5C2E7", orange="#FAB387", green="#A6E3A1",
        yellow="#F9E2AF", red="#F38BA8"),
    "One Dark": dict(
        bg0="#1B1D23", bg="#282C34", bg1="#2F343F", bg2="#3E4451", bg3="#4B5263", border="#5C6370",
        dim="#9DA5B4", fg="#DCDFE4", bright="#FFFFFF",
        blue="#61AFEF", purple="#C678DD", pink="#E06C75", orange="#D19A66", green="#98C379",
        yellow="#E5C07B", red="#BE5046"),
    "Matrix Hacker": dict(
        bg0="#000000", bg="#030A04", bg1="#071409", bg2="#0E2A12", bg3="#133617", border="#1F6B2A",
        dim="#4FBF62", fg="#A8FFB4", bright="#E0FFE4",
        blue="#00FF9C", purple="#B4FF6B", pink="#00E5FF", orange="#E8FF73", green="#39FF14",
        yellow="#FFF35C", red="#FF3B3B"),
    "Crimson Forensics": dict(
        bg0="#0B0506", bg="#140A0B", bg1="#1E0F11", bg2="#33171A", bg3="#3F1D21", border="#6B2E35",
        dim="#B08A8E", fg="#F0DADC", bright="#FFFFFF",
        blue="#FF7B7B", purple="#FFB3A7", pink="#FF2E4C", orange="#FFA552", green="#6EF0B0",
        yellow="#FFD166", red="#FF1744"),
    "Cyber Blue": dict(
        bg0="#050B14", bg="#0A1422", bg1="#0F1D30", bg2="#17304D", bg3="#1E3A5C", border="#2F5A85",
        dim="#8AA8C8", fg="#D6E6FF", bright="#FFFFFF",
        blue="#4FC3F7", purple="#9D8CFF", pink="#FF6AD5", orange="#FFB454", green="#3DFFB5",
        yellow="#FFE66D", red="#FF4D6D"),
    "High Contrast": dict(
        bg0="#000000", bg="#000000", bg1="#0D0D0D", bg2="#1F3A5F", bg3="#333333", border="#8A8A8A",
        dim="#C8C8C8", fg="#FFFFFF", bright="#FFFFFF",
        blue="#00BFFF", purple="#FF80FF", pink="#FF6E6E", orange="#FFB000", green="#00FF00",
        yellow="#FFFF00", red="#FF2020"),
}


def rgb(color):
    color = color.lstrip("#")
    return tuple(int(color[i:i + 2], 16) for i in (0, 2, 4))


def hexc(value):
    return "#" + "".join("%02X" % max(0, min(255, round(c))) for c in value)


def mix(a, b, t):
    """t = 0 -> a, t = 1 -> b"""
    a, b = rgb(a), rgb(b)
    return hexc(tuple(a[i] + (b[i] - a[i]) * t for i in range(3)))


def build_map(p):
    m = {}
    # Background / neutral ramp of the Dark theme
    m["#000000"] = mix(p["bg0"], "#000000", 0.5)
    m["#111111"] = p["bg0"]
    m["#212121"] = p["bg"]
    m["#222222"] = p["bg"]
    m["#282828"] = mix(p["bg"], p["bg1"], 0.5)
    m["#2A2B2F"] = mix(p["bg"], p["bg1"], 0.6)
    m["#2C2C38"] = mix(p["bg"], p["blue"], 0.12)  # traced instructions
    m["#313131"] = p["bg1"]
    m["#383838"] = mix(p["bg1"], p["bg2"], 0.5)
    m["#414141"] = p["bg2"]
    m["#424242"] = p["bg2"]
    m["#454545"] = mix(p["bg2"], p["bg3"], 0.4)
    m["#4A4A4A"] = mix(p["bg2"], p["bg3"], 0.7)
    m["#515151"] = p["bg3"]
    m["#58595A"] = mix(p["bg3"], p["border"], 0.35)
    m["#5F5F5F"] = mix(p["bg3"], p["border"], 0.6)
    m["#646464"] = mix(p["bg3"], p["border"], 0.75)
    m["#717171"] = p["border"]
    m["#787876"] = mix(p["border"], p["dim"], 0.15)
    m["#808080"] = mix(p["border"], p["dim"], 0.4)
    m["#878787"] = mix(p["border"], p["dim"], 0.55)
    m["#909090"] = mix(p["border"], p["dim"], 0.7)
    m["#A0A0A0"] = p["dim"]
    m["#A8A8A8"] = mix(p["dim"], p["fg"], 0.2)
    m["#C0C0C0"] = mix(p["dim"], p["fg"], 0.6)
    m["#C8C8C8"] = mix(p["dim"], p["fg"], 0.7)
    m["#E0E0E0"] = p["fg"]
    m["#F0F0F0"] = mix(p["fg"], p["bright"], 0.5)
    m["#FFFFFF"] = p["bright"]
    # Syntax accents
    m["#89A2F6"] = p["blue"]
    m["#0000FF"] = p["blue"]
    m["#B794F6"] = p["purple"]
    m["#000080"] = p["purple"]  # SSE registers (navy is unreadable on dark backgrounds)
    m["#F55F86"] = p["pink"]
    m["#F88478"] = p["orange"]
    m["#B3F575"] = p["green"]
    m["#A6F93E"] = p["green"]
    m["#93EE62"] = p["green"]
    m["#00FF00"] = p["green"]
    m["#00DD00"] = p["green"]
    m["#88B857"] = mix(p["green"], p["bg"], 0.2)
    m["#008000"] = mix(p["green"], p["bg"], 0.4)
    m["#E1EA76"] = p["yellow"]
    m["#E6E976"] = p["yellow"]
    m["#FFFF00"] = p["yellow"]
    m["#969600"] = mix(p["yellow"], p["bg"], 0.4)
    m["#828229"] = mix(p["yellow"], p["bg"], 0.5)
    m["#5C4A00"] = mix(p["yellow"], p["bg"], 0.7)  # call stack highlight background
    m["#EF5350"] = p["red"]
    m["#C60000"] = p["red"]
    m["#DD0000"] = p["red"]
    m["#FF0000"] = p["red"]
    m["#C54441"] = mix(p["red"], p["bg"], 0.2)
    m["#AA0000"] = mix(p["red"], p["bg"], 0.3)
    m["#AA3A38"] = mix(p["red"], p["bg"], 0.35)
    m["#913230"] = mix(p["red"], p["bg"], 0.45)
    m["#C24000"] = mix(mix(p["orange"], p["red"], 0.5), p["bg"], 0.25)  # current thread
    return m


def recolor(text, color_map, unmapped):
    def repl(match):
        key = match.group(0).upper()
        if key in color_map:
            return color_map[key]
        unmapped.add(key)
        return match.group(0)
    return re.sub(r"#[0-9A-Fa-f]{6}\b", repl, text)


def generate(name, palette):
    target = os.path.join(ROOT, name)
    if os.path.isdir(target):
        shutil.rmtree(target)
    shutil.copytree(DARK, target)
    color_map = build_map(palette)
    unmapped = set()
    for file_name in ("style.css", "style.ini"):
        path = os.path.join(target, file_name)
        with open(path, "r", encoding="utf-8") as f:
            text = f.read()
        text = recolor(text, color_map, unmapped)
        # Named colors in the Dark stylesheet
        if file_name == "style.css":
            text = re.sub(r"color:\s*white;", "color: %s;" % palette["bright"], text)
            text = re.sub(r"color:\s*grey;", "color: %s;" % palette["dim"], text)
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write(text)
    index = os.path.join(target, "index.theme")
    with open(index, "r", encoding="utf-8") as f:
        text = f.read()
    text = re.sub(r"(?m)^Name=.*$", "Name=" + name, text)
    text = re.sub(r"(?m)^Comment=.*$", "Comment=%s icon theme (S4udiRoot)" % name, text)
    with open(index, "w", encoding="utf-8", newline="") as f:
        f.write(text)
    print("Created theme: %-18s%s" % (name, ("  unmapped: " + ", ".join(sorted(unmapped))) if unmapped else ""))


if __name__ == "__main__":
    if not os.path.isdir(DARK):
        raise SystemExit("Dark theme not found at " + DARK)
    for theme_name, theme_palette in THEMES.items():
        generate(theme_name, theme_palette)
