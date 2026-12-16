# Make Oui.h for NetScope: who made a device, from the first half of its MAC address.
#
# Source: the IEEE MA-L registry (oui.txt), public, from standards-oui.ieee.org/oui/oui.txt
# (the Python package netaddr also carries a copy in netaddr/eui/oui.txt).
#
#   python3 make_oui.py oui.txt > ../Oui.h
#
# Only brands found in homes are kept (a full list would take 600 KB), each under a
# short name that fits the screen. Everything else shows as UNKNOWN; a private
# (randomised) address shows as PRIVATE.
import re, sys

# short name, pattern on the IEEE company name (first match wins)
BRANDS = [
    ("APPLE", r"^Apple"), ("SAMSUNG", r"^Samsung|^SAMSUNG"), ("XIAOMI", r"Xiaomi"), ("HUAWEI", r"^HUAWEI|^Huawei"),
    ("HONOR", r"^Honor Device"), ("GOOGLE", r"^Google"), ("AMAZON", r"^Amazon"), ("SONY", r"^Sony"),
    ("LG", r"^LG Electronics|^LG Innotek"), ("MICROSOFT", r"^Microsoft"), ("INTEL", r"^Intel Corporate"),
    ("DELL", r"^Dell"), ("HP", r"^HP Inc|^Hewlett Packard$|^Hewlett-Packard"), ("LENOVO", r"^Lenovo|^LCFC"),
    ("ASUS", r"^ASUSTek|^ASUS"), ("ACER", r"^Acer"), ("NINTENDO", r"^Nintendo"), ("ROKU", r"^Roku"),
    ("SONOS", r"^Sonos"), ("BOSE", r"^Bose"), ("RASPBERRY", r"^Raspberry Pi"), ("ESPRESSIF", r"^Espressif"),
    ("TP-LINK", r"^TP-LINK|^TP-Link"), ("NETGEAR", r"^NETGEAR|^Netgear"), ("D-LINK", r"^D-Link|^D-LINK"),
    ("LINKSYS", r"^Linksys|^Belkin"), ("UBIQUITI", r"^Ubiquiti"), ("EERO", r"^eero"), ("ZYXEL", r"^Zyxel|^ZyXEL"),
    ("ARRIS", r"^ARRIS|^Arris"), ("SAGEMCOM", r"^Sagemcom"), ("TECHNICOLOR", r"^Technicolor|^Vantiva"),
    ("AVM", r"^AVM "), ("MIKROTIK", r"^Routerboard|^MikroTik"), ("CISCO", r"^Cisco"), ("ARUBA", r"^Aruba"),
    ("ZTE", r"^zte|^ZTE"), ("NOKIA", r"^Nokia"), ("OPPO", r"OPPO"), ("VIVO", r"^vivo Mobile"),
    ("ONEPLUS", r"^OnePlus"), ("REALME", r"^Realme"), ("MOTOROLA", r"^Motorola Mobility"), ("TCL", r"^TCL|^TCT mobile"),
    ("HISENSE", r"^Hisense"), ("VIZIO", r"^VIZIO|^Vizio"), ("PANASONIC", r"^Panasonic"), ("SHARP", r"^Sharp|^SHARP"),
    ("PHILIPS", r"^Philips|^Signify"), ("TUYA", r"Tuya"), ("SHELLY", r"^Allterco|^Shelly"),
    ("HIKVISION", r"Hikvision"), ("DAHUA", r"Dahua"), ("REOLINK", r"Reolink"), ("WYZE", r"^Wyze"),
    ("RING", r"^Ring LLC"), ("NEST", r"^Nest Labs"), ("ECOBEE", r"^ecobee"), ("FITBIT", r"^Fitbit"),
    ("GARMIN", r"^Garmin"), ("CANON", r"^Canon"), ("EPSON", r"^Seiko Epson"), ("BROTHER", r"^Brother"),
    ("SYNOLOGY", r"^Synology"), ("QNAP", r"^QNAP"), ("TESLA", r"^Tesla"), ("NVIDIA", r"^NVIDIA|^Nvidia"),
    ("VALVE", r"^Valve"), ("MEDIATEK", r"^MediaTek"), ("REALTEK", r"^Realtek|^REALTEK"), ("MURATA", r"^Murata"),
    ("AZUREWAVE", r"^AzureWave"), ("LITEON", r"^Liteon|^LITE-ON"), ("FOXCONN", r"^Hon Hai|^FOXCONN|^Foxconn"),
    ("WISTRON", r"^Wistron"), ("TEXAS INSTR", r"^Texas Instruments"), ("SILABS", r"^Silicon Laboratories"),
    ("ITEAD", r"^Shenzhen Itead|^ITEAD"), ("BROADLINK", r"BroadLink|Broadlink"),
    ("SKYWORTH", r"Skyworth"), ("GOPRO", r"^GoPro"), ("DJI", r"^SZ DJI|^DJI"), ("LOGITECH", r"^Logitech"),
    ("RAZER", r"^Razer"), ("ANKER", r"^Anker"), ("XBOX", r"^Microsoft Xbox"), ("PLAYSTATION", r"^Sony Interactive"),
    ("HUMAX", r"^HUMAX|^Humax"), ("SKY", r"^SKY UK|^Sky UK"), ("TELSTRA", r"^Telstra"), ("BT", r"^British Telecommunications"),
    ("AMPAK", r"^AMPAK"), ("UNIVERSAL ELEC", r"^Universal Electronics"), ("CHROMECAST", r"^Chromecast"),
]
# more specific names first (Sony Interactive before Sony, Microsoft Xbox before Microsoft)
BRANDS.sort(key=lambda b: 0 if b[0] in ("PLAYSTATION", "XBOX", "HONOR", "LG") else 1)

rows = {}
for line in open(sys.argv[1], encoding="utf-8", errors="replace"):
    m = re.match(r"^([0-9A-F]{2})-([0-9A-F]{2})-([0-9A-F]{2})\s+\(hex\)\s+(.+?)\s*$", line)
    if not m:
        continue
    oui = int(m.group(1) + m.group(2) + m.group(3), 16)
    org = m.group(4)
    for short, pat in BRANDS:
        if re.search(pat, org):
            rows[oui] = short
            break

names = sorted(set(rows.values()))
print("// Made by tools/make_oui.py from the IEEE MA-L registry (oui.txt) - do not edit by hand.")
print(f"// {len(rows)} prefixes of {len(names)} brands found in homes; other makers show as UNKNOWN.")
print("#pragma once")
print("#include <stdint.h>")
print(f"static const char *const OUI_NAMES[{len(names)}] = {{")
for i in range(0, len(names), 8):
    print("  " + ", ".join(f'"{n}"' for n in names[i:i + 8]) + ",")
print("};")
print("// (prefix << 8) | brand, sorted by prefix")
print(f"static const uint32_t OUI_TABLE[{len(rows)}] = {{")
items = sorted(rows.items())
for i in range(0, len(items), 8):
    print("  " + ", ".join(f"0x{o:06X}{names.index(n):02X}" for o, n in items[i:i + 8]) + ",")
print("};")
print(f"static const int OUI_COUNT = {len(rows)};")
