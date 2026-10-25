import sys
from collections import defaultdict
sys.path.insert(0, "tools")
from mem_map_report import parse_map, DEFAULT_MAP

items = parse_map(DEFAULT_MAP)
tot = sum(s for _, s, _ in items)
print("items", len(items), "total", tot, f"{tot/1048576:.2f} MB")
secs = defaultdict(int)
objs = defaultdict(int)
for sec, s, o in items:
    secs[sec] += s
    objs[o] += s
print("top sections:")
for k, v in sorted(secs.items(), key=lambda kv: -kv[1])[:8]:
    print(f"  {v/1024:9.1f}K  {k}")
print("top objects:")
for k, v in sorted(objs.items(), key=lambda kv: -kv[1])[:6]:
    print(f"  {v/1024:9.1f}K  {k[-60:]}")
