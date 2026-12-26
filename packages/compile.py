"""Compile the single-byte profile subset without running package code."""
import json
from pathlib import Path
import struct
import sys


def gains(art):
    values=[asset["gain"] for asset in art]
    if len(values)!=2 or not all(type(v) is int and 0<=v<=256 for v in values):
        raise ValueError("invalid gallery gain")
    return dict(ARS_GAIN_A=str(values[0]),ARS_GAIN_B=str(values[1]))


def compile_plan(data):
    if data["manifest"]["format"] != "draft-0.1":
        raise ValueError("unsupported format")
    profile = data["profile"]
    obs, = profile["observations"]
    if obs["kind"] != "ram.u8" or obs["at"] != "frame_end" or profile["fallback"] != "original":
        raise ValueError("unsupported observation or fallback")
    addr = obs["address"]
    if type(addr) is not int or not 0 <= addr < 2048:
        raise ValueError("only low RAM is supported")
    slots = data["manifest"].get("slots", ["gallery.entrance", "gallery.deep"])
    if len(slots) != 2 or len(set(slots)) != 2 or set(slots) != set(data["art"]):
        raise ValueError("expected two distinct art slots")
    table = bytearray(256)
    for rule in profile["rules"]:
        if set(rule["when"]) != {obs["id"]}:
            raise ValueError("unexpected predicate")
        cond = rule["when"][obs["id"]]
        if type(cond) is int:
            low = high = cond
        elif isinstance(cond, dict) and set(cond) == {"min", "max"}:
            low, high = cond["min"], cond["max"]
        else:
            raise ValueError("invalid range")
        if type(low) is not int or type(high) is not int or not 0 <= low <= high <= 255:
            raise ValueError("invalid byte")
        for value in range(low, high+1):
            if table[value]:
                raise ValueError("ambiguous rule")
            table[value] = slots.index(rule["emit"])+1
    return struct.pack("<4sH", b"ARP1", addr) + table


if __name__ == "__main__":
    plan = compile_plan(json.loads(Path(sys.argv[1]).read_text()))
    Path(sys.argv[2]).write_bytes(plan)
