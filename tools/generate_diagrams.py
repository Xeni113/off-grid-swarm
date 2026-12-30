#!/usr/bin/env python3
"""Generate the project's self-contained, offline SVG architecture diagrams."""

import xml.etree.ElementTree as ET
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent
OUTPUT = ROOT / "docs" / "diagrams"
SVG_NS = "http://www.w3.org/2000/svg"
ET.register_namespace("", SVG_NS)

NAVY = "#0b1422"
PANEL = "#132238"
PANEL_LIGHT = "#192c45"
TEXT = "#e8f0fa"
MUTED = "#9fb1c7"
TEAL = "#32d2bd"
BLUE = "#5da7ff"
AMBER = "#ffc15a"
RED = "#ff7474"
GREEN = "#79d99a"
GRID = "#30445d"
FONT = "Inter, Segoe UI, Arial, sans-serif"


def tag(name):
    return f"{{{SVG_NS}}}{name}"


class Diagram:
    def __init__(self, title, subtitle, width, height):
        self.width = width
        self.height = height
        self.root = ET.Element(tag("svg"), {
            "width": str(width), "height": str(height),
            "viewBox": f"0 0 {width} {height}", "role": "img",
            "aria-label": title,
        })
        defs = ET.SubElement(self.root, tag("defs"))
        for marker_id, color in (("arrow-teal", TEAL), ("arrow-blue", BLUE),
                                 ("arrow-amber", AMBER), ("arrow-muted", MUTED),
                                 ("arrow-red", RED)):
            marker = ET.SubElement(defs, tag("marker"), {
                "id": marker_id, "viewBox": "0 0 10 10", "refX": "8",
                "refY": "5", "markerWidth": "8", "markerHeight": "8",
                "orient": "auto-start-reverse",
            })
            ET.SubElement(marker, tag("path"), {"d": "M 0 0 L 10 5 L 0 10 z", "fill": color})
        ET.SubElement(self.root, tag("rect"), {
            "width": "100%", "height": "100%", "fill": NAVY,
        })
        self.text(52, 56, title, 30, TEXT, weight="700")
        self.text(54, 88, subtitle, 15, MUTED)

    def rect(self, x, y, width, height, fill=PANEL, stroke=GRID,
             radius=16, stroke_width=1.5):
        return ET.SubElement(self.root, tag("rect"), {
            "x": str(x), "y": str(y), "width": str(width), "height": str(height),
            "rx": str(radius), "fill": fill, "stroke": stroke,
            "stroke-width": str(stroke_width),
        })

    def text(self, x, y, value, size=15, color=TEXT, weight="400",
             anchor="start", family=FONT):
        element = ET.SubElement(self.root, tag("text"), {
            "x": str(x), "y": str(y), "fill": color,
            "font-size": str(size), "font-family": family,
            "font-weight": weight, "text-anchor": anchor,
        })
        element.text = str(value)
        return element

    def multiline(self, x, y, lines, size=14, color=TEXT, line_height=21,
                  weight="400", anchor="start"):
        for index, line in enumerate(lines):
            self.text(x, y + index * line_height, line, size, color, weight, anchor)

    def line(self, x1, y1, x2, y2, color=TEAL, width=3, dashed=False,
             arrow=True):
        attrs = {
            "x1": str(x1), "y1": str(y1), "x2": str(x2), "y2": str(y2),
            "stroke": color, "stroke-width": str(width),
            "stroke-linecap": "round",
        }
        if dashed:
            attrs["stroke-dasharray"] = "8 7"
        if arrow:
            marker_color = {
                TEAL: "teal", BLUE: "blue", AMBER: "amber",
                RED: "red", MUTED: "muted",
            }.get(color, "teal")
            attrs["marker-end"] = f"url(#arrow-{marker_color})"
        return ET.SubElement(self.root, tag("line"), attrs)

    def polyline(self, points, color=TEAL, width=3, dashed=False, arrow=True):
        attrs = {
            "points": " ".join(f"{x},{y}" for x, y in points),
            "fill": "none", "stroke": color, "stroke-width": str(width),
            "stroke-linejoin": "round", "stroke-linecap": "round",
        }
        if dashed:
            attrs["stroke-dasharray"] = "8 7"
        if arrow:
            marker_color = {
                TEAL: "teal", BLUE: "blue", AMBER: "amber",
                RED: "red", MUTED: "muted",
            }.get(color, "teal")
            attrs["marker-end"] = f"url(#arrow-{marker_color})"
        return ET.SubElement(self.root, tag("polyline"), attrs)

    def write(self, filename):
        path = OUTPUT / filename
        ET.ElementTree(self.root).write(path, encoding="utf-8", xml_declaration=True)
        return path


def architecture():
    d = Diagram(
        "Three-tier off-grid swarm system architecture",
        "Autonomous flood telemetry from river surface to local rescue operations — no cloud dependency",
        1580, 860,
    )
    cards = [
        (48, "TIER 1  ·  FLOATING BUOY-BOTS", TEAL),
        (430, "TIER 2  ·  FIXED SHORE ANCHOR", BLUE),
        (812, "TIER 3  ·  LORA-TO-USB GATEWAY", AMBER),
        (1194, "LOCAL RESCUE OPERATIONS", GREEN),
    ]
    for x, label, accent in cards:
        d.text(x + 150, 151, label, 13, accent, "700", "middle")

    d.rect(48, 178, 300, 446, PANEL, TEAL)
    d.text(198, 222, "BUOY_01", 22, TEXT, "700", "middle")
    d.text(198, 249, "ESP32-WROOM-32 · role 1", 13, MUTED, anchor="middle")
    d.rect(72, 272, 252, 128, PANEL_LIGHT, GRID, 12)
    d.text(92, 302, "SENSOR PAYLOAD", 13, TEAL, "700")
    d.multiline(92, 329, ["JSN-SR04T stage + rise rate", "BMP280 · IMU · GPS · battery"], 13, MUTED, 21)
    d.rect(72, 420, 252, 128, PANEL_LIGHT, GRID, 12)
    d.text(92, 450, "BUOY_02", 16, TEXT, "700")
    d.multiline(92, 477, ["Redundant sensor node", "FADCR relay + priority SOS"], 13, MUTED, 21)
    d.text(198, 591, "48-byte CRC-16 telemetry", 13, TEAL, "600", "middle")

    d.rect(430, 178, 300, 446, PANEL, BLUE)
    d.text(580, 222, "ANCHOR_01", 22, TEXT, "700", "middle")
    d.text(580, 249, "Fixed, elevated mesh relay", 13, MUTED, anchor="middle")
    d.rect(468, 282, 224, 114, PANEL_LIGHT, GRID, 12)
    d.text(580, 319, "FADCR ROUTING", 16, BLUE, "700", "middle")
    d.multiline(580, 348, ["Radio quality · drift", "relay battery · hop cost"], 13, MUTED, 21, anchor="middle")
    d.rect(468, 424, 224, 112, PANEL_LIGHT, GRID, 12)
    d.text(580, 461, "PRIORITY RELAY", 15, TEXT, "700", "middle")
    d.multiline(580, 489, ["SOS forward · TTL guard", "mesh fallback"], 13, MUTED, 21, anchor="middle")
    d.text(580, 590, "433.92 MHz LoRa", 13, BLUE, "600", "middle")

    d.rect(812, 178, 300, 446, PANEL, AMBER)
    d.text(962, 222, "GATEWAY_01", 22, TEXT, "700", "middle")
    d.text(962, 249, "ESP32 LoRa bridge · role 0", 13, MUTED, anchor="middle")
    d.rect(850, 282, 224, 114, PANEL_LIGHT, GRID, 12)
    d.text(962, 319, "PACKET VALIDATION", 15, AMBER, "700", "middle")
    d.multiline(962, 348, ["CRC-16 · duplicate guard", "SOS → ACK response"], 13, MUTED, 21, anchor="middle")
    d.rect(850, 424, 224, 112, PANEL_LIGHT, GRID, 12)
    d.text(962, 461, "USB SERIAL", 15, TEXT, "700", "middle")
    d.multiline(962, 489, ["115200 baud", "newline-delimited JSON"], 13, MUTED, 21, anchor="middle")
    d.text(962, 590, "No cellular uplink required", 13, AMBER, "600", "middle")

    d.rect(1194, 178, 338, 446, PANEL, GREEN)
    d.text(1363, 222, "OFFLINE RESCUE DASHBOARD", 17, TEXT, "700", "middle")
    d.text(1363, 249, "localhost:8050 · local assets only", 13, MUTED, anchor="middle")
    d.rect(1232, 282, 262, 114, PANEL_LIGHT, GRID, 12)
    d.text(1363, 319, "LIVE SITUATIONAL VIEW", 15, GREEN, "700", "middle")
    d.multiline(1363, 348, ["Stage · rate · GPS · PDR", "sensor health · mesh routes"], 13, MUTED, 21, anchor="middle")
    d.rect(1232, 424, 262, 112, PANEL_LIGHT, GRID, 12)
    d.text(1363, 461, "RESCUE ACTIONS", 15, TEXT, "700", "middle")
    d.multiline(1363, 489, ["SOS acknowledge · CSV log", "recorded replay · reports"], 13, MUTED, 21, anchor="middle")
    d.text(1363, 590, "Operator remains on-site", 13, GREEN, "600", "middle")

    for x1, x2, color, title, sub in (
        (348, 430, TEAL, "LoRa", "433.92 MHz"),
        (730, 812, BLUE, "LoRa", "433.92 MHz"),
        (1112, 1194, AMBER, "USB", "JSON · 115200"),
    ):
        d.line(x1 + 4, 372, x2 - 4, 372, color, 3)
        d.text((x1 + x2) / 2, 345, title, 12, color, "700", "middle")
        d.text((x1 + x2) / 2, 405, sub, 10, MUTED, anchor="middle")

    d.rect(48, 678, 1484, 112, "#101e30", GRID, 14)
    d.text(88, 719, "AUTONOMOUS FALLBACK", 16, TEAL, "700")
    d.text(88, 751, "Buoy → anchor → gateway → local dashboard stays operational when cellular towers fail.",
           15, TEXT)
    d.line(780, 735, 1002, 735, RED, 2, dashed=True, arrow=False)
    d.rect(1034, 704, 236, 62, "#291c29", RED, 12)
    d.text(1152, 730, "CELLULAR TOWERS", 13, RED, "700", "middle")
    d.text(1152, 750, "UNAVAILABLE", 12, MUTED, "700", "middle")
    d.line(1116, 710, 1190, 760, RED, 4, arrow=False)
    d.line(1190, 710, 1116, 760, RED, 4, arrow=False)
    d.text(1300, 735, "Store-and-forward mesh", 13, GREEN, "600")
    return d.write("system_architecture.svg")


def packet_frame():
    d = Diagram(
        "V3 SwarmPacket exact 48-byte frame layout",
        "48 packed bytes · little-endian fields · bit ranges count from byte 0 bit 0 (LSB) · CRC covers bytes 0–45",
        1600, 1180,
    )
    fields = [
        (0, 1, "magic", "0xA5 · frame marker"),
        (1, 1, "version", "0x03"),
        (2, 1, "pkt_type", "telemetry 1 · SOS 2 · ACK 3 · beacon 4"),
        (3, 1, "src_id", "origin node ID"),
        (4, 1, "dst_id", "destination ID"),
        (5, 1, "last_hop_id", "immediate sender"),
        (6, 1, "next_hop_id", "FADCR next hop · 0xFF fallback"),
        (7, 1, "hop_count", "relays traversed"),
        (8, 1, "ttl", "remaining relay budget"),
        (9, 1, "alert_level", "normal 0 · warning 1 · critical 2 · error 3 · SOS 4"),
        (10, 4, "seq", "uint32 · source sequence / ACK sequence"),
        (14, 2, "fault_mask", "uint16 · sensor and power flags"),
        (16, 2, "vbat_mv", "uint16 · battery millivolts"),
        (18, 2, "route_cost_x100", "uint16 · FADCR score × 1000"),
        (20, 2, "dist_mm", "int16 · distance mm · -1 unavailable"),
        (22, 2, "stage_mm", "int16 · stage mm · -1 unavailable"),
        (24, 2, "rate_mm_min", "int16 · rate mm/min · INT16_MIN unavailable"),
        (26, 2, "temp_c_x10", "int16 · °C × 10"),
        (28, 2, "press_pa_div10", "uint16 · pressure in 0.1 hPa"),
        (30, 2, "tilt_deg_x10", "uint16 · tilt in 0.1°"),
        (32, 2, "motion_mg", "uint16 · dynamic motion in mg"),
        (34, 4, "lat_e7", "int32 · latitude × 10⁷"),
        (38, 4, "lon_e7", "int32 · longitude × 10⁷"),
        (42, 1, "sats", "uint8 · satellite count"),
        (43, 1, "gps_valid", "uint8 · 1 valid fix · 0 no fix"),
        (44, 2, "reserved", "uint16 · zero in V3.0"),
        (46, 2, "crc16", "uint16 · CRC-16/CCITT-FALSE"),
    ]
    colors = [TEAL, BLUE, AMBER, GREEN, "#b895ff", RED]
    groups = []
    offset = 0
    for index, (start, size, _, _) in enumerate(fields):
        if start != offset:
            raise ValueError(f"packet field offset mismatch at byte {offset}")
        group = index if size == 1 else len(groups) + 1
        groups.append((start, start + size - 1, colors[group % len(colors)]))
        offset += size
    if offset != 48:
        raise ValueError(f"packet field layout totals {offset} bytes, expected 48")
    ruler_x, ruler_y, cell_w = 265, 130, 26
    d.text(54, 147, "BYTE RULER", 12, MUTED, "700")
    for byte in range(48):
        color = next(color for start, end, color in groups if start <= byte <= end)
        x = ruler_x + byte * cell_w
        d.rect(x, ruler_y, cell_w - 2, 34, color, color, 3, 0)
        d.text(x + (cell_w - 2) / 2, ruler_y + 22, f"{byte:02d}", 9, NAVY, "700", "middle")

    top = 205
    d.rect(54, top, 1492, 38, PANEL_LIGHT, GRID, 7)
    d.text(70, top + 25, "BYTE OFFSET", 11, MUTED, "700")
    d.text(210, top + 25, "BIT RANGE", 11, MUTED, "700")
    d.text(390, top + 25, "FIELD", 11, MUTED, "700")
    d.text(730, top + 25, "SIZE", 11, MUTED, "700")
    d.text(850, top + 25, "ENCODING / MEANING", 11, MUTED, "700")
    row_h = 31
    for row, (start, size, name, meaning) in enumerate(fields):
        y = top + 42 + row * row_h
        color = groups[row][2]
        if row % 2 == 0:
            d.rect(54, y, 1492, row_h - 1, "#0e1a2a", "#0e1a2a", 3, 0)
        end = start + size - 1
        bit_start, bit_end = start * 8, ((end + 1) * 8) - 1
        d.text(70, y + 21, f"{start:02d}" if size == 1 else f"{start:02d}–{end:02d}",
               12, TEXT, "600")
        d.text(210, y + 21, f"{bit_start}–{bit_end}", 12, MUTED)
        d.rect(370, y + 5, 6, 20, color, color, 3, 0)
        d.text(390, y + 21, name, 13, color, "700")
        d.text(730, y + 21, f"{size} byte" if size == 1 else f"{size} bytes", 12, TEXT)
        d.text(850, y + 21, meaning, 12, MUTED)

    footer_y = top + 42 + len(fields) * row_h + 22
    d.rect(54, footer_y, 1492, 58, "#112b36", TEAL, 10)
    d.text(78, footer_y + 25, "48 BYTES TOTAL", 14, TEAL, "700")
    d.text(285, footer_y + 25, "CRC coverage: bytes 0–45  ·  stored at bytes 46–47  ·  polynomial 0x1021  ·  init 0xFFFF",
           13, TEXT)
    d.text(285, footer_y + 45, "Multi-byte integers use little-endian byte order; packed struct has no alignment padding.",
           12, MUTED)
    return d.write("packet_frame_48b.svg")


def fadcr_flow():
    d = Diagram(
        "FADCR routing decision flow and shortest-hop comparison",
        "Choose resilient end-to-end routes using measured link quality, wave drift, relay battery, and hop count",
        1520, 980,
    )
    d.rect(54, 120, 1412, 132, "#102c38", TEAL, 18)
    d.text(82, 160, "NORMALIZED FADCR ROUTE COST", 14, TEAL, "700")
    d.text(82, 208, "C_ij = 0.40 L_ij + 0.25 D_i + 0.20 B_i + 0.15 H_j",
           28, TEXT, "700")
    d.text(940, 164, "Lower cost is preferred", 15, GREEN, "700")
    d.multiline(940, 192, ["L = link-quality penalty   D = wave-drift penalty",
                           "B = battery-depletion penalty   H = normalized hop cost"], 13, MUTED, 22)

    d.rect(54, 292, 255, 150, PANEL, BLUE)
    d.text(181, 329, "1 · OBSERVE", 16, BLUE, "700", "middle")
    d.multiline(181, 361, ["RSSI / SNR", "motion & wave drift",
                           "residual battery", "gateway hop distance"], 13, TEXT, 21, anchor="middle")
    d.rect(370, 292, 290, 150, PANEL, AMBER)
    d.text(515, 329, "2 · ENUMERATE", 16, AMBER, "700", "middle")
    d.multiline(515, 361, ["Fresh neighbor table", "candidate paths to gateway",
                           "expire stale or failed relays"], 13, TEXT, 22, anchor="middle")
    d.line(309, 367, 370, 367, BLUE)

    d.rect(725, 276, 330, 188, PANEL, TEAL, 17, 2)
    d.text(890, 316, "FADCR", 19, TEAL, "700", "middle")
    d.text(890, 345, "Score each candidate route", 14, TEXT, "600", "middle")
    d.text(890, 378, "C(route) = weighted mean", 14, MUTED, anchor="middle")
    d.text(890, 408, "arg min C(route)", 18, GREEN, "700", "middle")
    d.line(660, 345, 725, 345, TEAL)

    d.rect(725, 510, 330, 166, PANEL, BLUE)
    d.text(890, 550, "SHORTEST-HOP BASELINE", 16, BLUE, "700", "middle")
    d.text(890, 581, "Count edges only", 14, TEXT, "600", "middle")
    d.text(890, 613, "arg min hops(route)", 18, BLUE, "700", "middle")
    d.text(890, 646, "Ignores drift and battery state", 12, MUTED, anchor="middle")
    d.line(660, 390, 690, 390, MUTED)
    d.polyline([(690, 390), (690, 592), (725, 592)], MUTED, 2)

    d.rect(1120, 276, 346, 188, "#102b25", GREEN, 17)
    d.text(1293, 315, "WAVE DRIFT + RSSI DROP", 15, AMBER, "700", "middle")
    d.multiline(1293, 350, ["Weak direct buoy link raises L.", "FADCR shifts to a stable anchor",
                            "if its combined cost is lower."], 13, TEXT, 22, anchor="middle")
    d.rect(1120, 510, 346, 166, "#2b2114", AMBER, 17)
    d.text(1293, 548, "BATTERY DEPLETION", 15, AMBER, "700", "middle")
    d.multiline(1293, 581, ["Low relay energy raises B.", "FADCR can avoid the depleted",
                            "shortest-hop relay."], 13, TEXT, 22, anchor="middle")
    d.polyline([(1055, 326), (1085, 326), (1085, 359), (1120, 359)], TEAL)
    d.polyline([(1055, 418), (1085, 418), (1085, 592), (1120, 592)], BLUE)

    d.rect(54, 726, 1412, 174, "#101a29", GRID, 17)
    d.text(82, 766, "DECISION UNDER DEGRADATION", 15, TEXT, "700")
    d.rect(82, 790, 610, 82, PANEL_LIGHT, TEAL, 11)
    d.text(106, 821, "FADCR", 14, TEAL, "700")
    d.text(205, 821, "May choose a longer, healthier, higher-energy route", 13, TEXT)
    d.text(205, 846, "and reroute again as neighbor metrics change.", 12, MUTED)
    d.rect(728, 790, 710, 82, PANEL_LIGHT, BLUE, 11)
    d.text(752, 821, "SHORTEST-HOP", 14, BLUE, "700")
    d.text(900, 821, "Always picks the fewest edges, even if a relay is", 13, TEXT)
    d.text(900, 846, "drifting or depleted; useful as a simple comparison baseline.", 12, MUTED)
    return d.write("fadcr_routing_flow.svg")


def hardware_wiring():
    d = Diagram(
        "ESP32-WROOM-32 off-grid buoy hardware wiring",
        "Verified GPIO map · signal direction and alternate pin probes shown · level-shift all 5 V ECHO signals",
        1780, 1120,
    )
    d.rect(600, 225, 570, 735, "#12263d", BLUE, 22, 2)
    d.text(885, 270, "ESP32-WROOM-32", 25, TEXT, "700", "middle")
    d.text(885, 298, "3.3 V logic · common ground", 14, MUTED, anchor="middle")
    d.rect(762, 340, 248, 540, "#0b1727", GRID, 14)
    d.text(886, 375, "PIN / BUS MAP", 13, BLUE, "700", "middle")
    pin_rows = [
        ("SPI SCK", "GPIO 18"), ("SPI MISO", "GPIO 19"), ("SPI MOSI", "GPIO 23"),
        ("LoRa NSS", "GPIO 27 / 5"), ("LoRa RESET", "GPIO 14"), ("LoRa DIO0", "GPIO 26"),
        ("I2C SDA", "GPIO 21"), ("I2C SCL", "GPIO 22"), ("Sonar TRIG", "GPIO 4 / 32"),
        ("Sonar ECHO", "GPIO 2 / 33"), ("GPS UART RX", "GPIO 16"), ("GPS UART TX", "GPIO 17"),
        ("Battery ADC", "GPIO 34"),
    ]
    for i, (name, pin) in enumerate(pin_rows):
        y = 409 + i * 34
        d.text(784, y, name, 12, MUTED)
        d.text(988, y, pin, 12, TEXT, "700", "end")

    d.rect(55, 235, 450, 198, PANEL, AMBER)
    d.text(280, 273, "RA-02 · SX1278 LoRa", 18, AMBER, "700", "middle")
    d.multiline(82, 308, ["433.92 MHz · SPI", "SCK 18 · MISO 19 · MOSI 23",
                           "NSS auto-probe 27 → 5", "RESET 14 · DIO0 26"], 13, TEXT, 25)
    spi_nets = (
        ("SCK", 315, 409, AMBER),
        ("MISO", 337, 443, BLUE),
        ("MOSI", 359, 477, TEAL),
        ("NSS", 381, 511, RED),
        ("RESET", 403, 545, MUTED),
        ("DIO0", 425, 579, GREEN),
    )
    for name, source_y, pin_y, color in spi_nets:
        d.line(505, source_y, 600, pin_y, color, 2)
        label_y = source_y + (pin_y - source_y) * 0.42 - 4
        d.text(548, label_y, name, 9, color, "700", "middle")

    d.rect(55, 475, 450, 168, PANEL, TEAL)
    d.text(280, 513, "BMP280 + MPU-6050/6500", 17, TEAL, "700", "middle")
    d.multiline(82, 550, ["Shared I²C bus · SDA GPIO 21", "SCL GPIO 22",
                           "BMP280 0x76 / 0x77 · IMU 0x68 / 0x69"], 13, TEXT, 25)
    d.polyline([(505, 558), (550, 558), (550, 613), (600, 613)], TEAL, 2)
    d.polyline([(505, 590), (570, 590), (570, 647), (600, 647)], BLUE, 2)
    d.text(550, 605, "SDA 21", 10, TEAL, "700", "middle")
    d.text(570, 670, "SCL 22", 10, BLUE, "700", "middle")

    d.rect(1265, 235, 460, 226, PANEL, RED)
    d.text(1495, 273, "JSN-SR04T / SR04M-2", 18, RED, "700", "middle")
    d.multiline(1292, 308, ["TRIG GPIO 4 or 32", "ECHO GPIO 2 or 33",
                            "Sensor may drive ECHO at 5 V",
                            "Share ground; protect ESP32 inputs"], 13, TEXT, 24)
    d.polyline([(1170, 681), (1200, 681), (1200, 340), (1265, 340)], RED, 2)
    d.polyline([(1170, 715), (1238, 715), (1238, 380), (1265, 380)], AMBER, 2)
    d.text(1200, 669, "TRIG 4/32", 10, RED, "700", "middle")
    d.text(1238, 736, "ECHO 2/33", 10, AMBER, "700", "middle")
    d.rect(1285, 390, 420, 60, "#241c27", RED, 8)
    d.text(1296, 419, "5 V", 11, RED, "700")
    d.line(1320, 414, 1340, 414, RED, 2)
    d.rect(1340, 402, 48, 24, PANEL_LIGHT, RED, 4)
    d.text(1364, 419, "R1", 10, TEXT, "700", "middle")
    d.line(1388, 414, 1414, 414, RED, 2)
    d.line(1414, 414, 1414, 428, RED, 2, arrow=False)
    d.rect(1398, 428, 32, 16, PANEL_LIGHT, RED, 4)
    d.text(1414, 440, "R2", 9, TEXT, "700", "middle")
    d.line(1414, 444, 1414, 447, RED, 2, arrow=False)
    d.line(1406, 447, 1422, 447, RED, 2, arrow=False)
    d.line(1414, 414, 1482, 414, RED, 2)
    d.text(1490, 419, "3.3 V GPIO", 11, RED, "700")

    d.rect(1265, 505, 460, 164, PANEL, BLUE)
    d.text(1495, 543, "NEO-6M GPS · UART1", 18, BLUE, "700", "middle")
    d.multiline(1292, 581, ["GPS TX → ESP32 RX GPIO 16", "ESP32 TX GPIO 17 → GPS RX",
                            "9600 baud · common ground"], 13, TEXT, 25)
    d.polyline([(1170, 749), (1200, 749), (1200, 590), (1265, 590)], BLUE, 2)
    d.polyline([(1170, 783), (1238, 783), (1238, 625), (1265, 625)], TEAL, 2)
    d.text(1200, 738, "RX 16", 10, BLUE, "700", "middle")
    d.text(1238, 805, "TX 17", 10, TEAL, "700", "middle")

    d.rect(1265, 715, 460, 245, PANEL, GREEN)
    d.text(1495, 753, "SOLAR + BATTERY POWER", 18, GREEN, "700", "middle")
    d.rect(1290, 784, 100, 72, PANEL_LIGHT, AMBER, 9)
    d.text(1340, 813, "SOLAR", 13, AMBER, "700", "middle")
    d.text(1340, 835, "PANEL", 11, MUTED, anchor="middle")
    d.rect(1425, 784, 112, 72, PANEL_LIGHT, BLUE, 9)
    d.text(1481, 813, "CN3065", 13, BLUE, "700", "middle")
    d.text(1481, 835, "solar charger", 11, MUTED, anchor="middle")
    d.rect(1570, 784, 126, 72, PANEL_LIGHT, GREEN, 9)
    d.text(1633, 813, "18650", 13, GREEN, "700", "middle")
    d.text(1633, 835, "1-cell Li-ion", 11, MUTED, anchor="middle")
    d.line(1390, 820, 1425, 820, AMBER, 2)
    d.line(1537, 820, 1570, 820, GREEN, 2)
    d.text(1292, 892, "Battery + → R1/R2 divider → GPIO 34 ADC", 13, TEXT)
    d.text(1292, 921, "Use a protected cell, chemistry-compatible charger, and calibrated divider.", 11, MUTED)
    d.polyline([(1170, 817), (1218, 817), (1218, 914), (1265, 914)], GREEN, 2)
    d.text(1218, 801, "GPIO 34", 10, GREEN, "700", "middle")

    d.rect(55, 705, 450, 255, "#111e30", GRID, 16)
    d.text(82, 746, "ASSEMBLY NOTES", 15, TEXT, "700")
    d.multiline(82, 782, [
        "• LoRa NSS probes GPIO 27, then GPIO 5.",
        "• Sonar pin pairs are alternatives, not simultaneous.",
        "• Keep GPIO 2 clear during boot and flashing.",
        "• Battery divider output must stay within ADC limits.",
        "• Connect the matched antenna before transmitting.",
        "• Keep electronics dry; route sensor cable through glands.",
    ], 12, MUTED, 27)
    d.text(55, 1018, "Signal directions are shown from the ESP32 perspective; verify module revisions and voltage limits before power-up.",
           12, MUTED)
    return d.write("hardware_wiring_esp32.svg")


def main():
    OUTPUT.mkdir(parents=True, exist_ok=True)
    generated = (
        architecture(),
        packet_frame(),
        fadcr_flow(),
        hardware_wiring(),
    )
    for path in generated:
        print(f"[SVG] {path.relative_to(ROOT)} ({path.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
