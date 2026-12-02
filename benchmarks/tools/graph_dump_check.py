#!/usr/bin/env python3
# FellowEngine (decision 0444): checks render graphs printed by rendering/fellow/debug/graph_dump (which also prints
# every command's resources) for reads that no barrier made a write visible to.
#
#     python benchmarks/tools/graph_dump_check.py <engine log> [--graph N] [--from M] [--stages] [--all]
#
# --from M checks the dumped graphs M to N as one sequence (a write in one graph, its read in a later one); --stages
# counts a barrier for a write only when its source stages hold the writer's, for a read only when its destination
# stages hold the read's (the indirect stage for indirect arguments, the vertex input for vertices and indices...).
#
# The graph's groups (levels) run in the printed order, each after its barrier. A resource written in one group and read
# in a later one needs, in a barrier between them, the reader's access in the destination access (a global memory
# barrier, or an image barrier on that texture), or any read (MEMORY_READ). A read in the same group as a write of the
# same resource is reported too (the group's commands run without a barrier between them). Writes of earlier frames are
# not in the dump: a resource's first use in the graph is taken as visible. Without --stages execution dependencies are
# not checked.

import argparse
import re
import sys
from collections import defaultdict

# RenderingDeviceGraph::ResourceUsage -> (read access bits, write access bits), as _usage_to_access_bits() gives them.
USAGE = {
	0: (0, 0),  # none
	1: (0x800, 0),  # copy from
	2: (0, 0x1000),  # copy to
	3: (0x2000000, 0),  # resolve from
	4: (0, 0x4000000),  # resolve to
	5: (0x8, 0),  # uniform buffer read
	6: (0x1, 0),  # indirect buffer read
	7: (0x20, 0),  # texture buffer read
	8: (0x20, 0x40),  # texture buffer read write
	9: (0x20, 0),  # storage buffer read
	10: (0x20, 0x40),  # storage buffer read write
	11: (0x4, 0),  # vertex buffer read
	12: (0x2, 0),  # index buffer read
	13: (0x20, 0),  # texture sample
	14: (0x20, 0),  # storage image read
	15: (0x20, 0x40),  # storage image read write
	16: (0x80, 0x100),  # color attachment
	17: (0x200, 0x400),  # depth stencil attachment
	18: (0x800000, 0),  # shading rate
	19: (0x1000000, 0),  # density map
	20: (0x8000, 0x10000),  # general
	21: (0x200000, 0),  # acceleration structure read
	22: (0x200000, 0x400000),  # acceleration structure read write
}
USAGE_NAME = {
	1: "copy from", 2: "copy to", 3: "resolve from", 4: "resolve to", 5: "uniform", 6: "indirect", 7: "texel read",
	8: "texel rw", 9: "storage read", 10: "storage rw", 11: "vertex", 12: "index", 13: "sample", 14: "image read",
	15: "image rw", 16: "color attachment", 17: "depth attachment", 20: "general", 21: "as read", 22: "as rw",
}
MEMORY_READ = 0x8000

RE_GRAPH = re.compile(r"graph dump: a graph of (\d+) commands")
RE_LEVEL = re.compile(r"graph dump: level (\d+), (\d+) commands")
RE_CMD = re.compile(r"graph dump:   #(\d+) (.+?) \[(.*?)\] crumb (0x[0-9a-f]+), stages (0x[0-9a-f]+) -> (0x[0-9a-f]+), access (0x[0-9a-f]+) -> (0x[0-9a-f]+)")
RE_USES = re.compile(r"graph dump:     uses (.*)")
RE_BAR = re.compile(r"graph dump:   barrier: stages (0x[0-9a-f]+) -> (0x[0-9a-f]+), access (0x[0-9a-f]+) -> (0x[0-9a-f]+)")
RE_IMG = re.compile(r"graph dump:     image (0x[0-9a-f]+): layout (\d+) -> (\d+), access (0x[0-9a-f]+) -> (0x[0-9a-f]+)")


def parse(path):
	graphs = []
	group = None
	command = None
	for line in open(path, encoding="utf-8", errors="replace"):
		m = RE_GRAPH.search(line)
		if m:
			graphs.append({"commands": int(m.group(1)), "groups": []})
			group = None
			continue
		if not graphs:
			continue
		m = RE_LEVEL.search(line)
		if m:
			group = {"level": int(m.group(1)), "commands": [], "barrier": None, "images": []}
			graphs[-1]["groups"].append(group)
			continue
		if group is None:
			continue
		m = RE_CMD.search(line)
		if m:
			command = {"index": int(m.group(1)), "type": m.group(2), "label": m.group(3), "self": int(m.group(6), 16), "uses": []}
			group["commands"].append(command)
			continue
		m = RE_USES.search(line)
		if m and command is not None:
			for u in m.group(1).split():
				kind = u[0]
				rid, usage = u[1:].split(":")
				rid = rid.split("/")[0]  # a slice: its own view (its image barriers name it), then its texture
				command["uses"].append((kind, int(rid, 16), int(usage)))
			continue
		m = RE_BAR.search(line)
		if m:
			group["barrier"] = tuple(int(x, 16) for x in m.groups())
			continue
		m = RE_IMG.search(line)
		if m:
			group["images"].append((int(m.group(1), 16), int(m.group(4), 16), int(m.group(5), 16)))
	return graphs


SHADER_STAGES = 0x8 | 0x10 | 0x20 | 0x40 | 0x80 | 0x800 | 0x200000
ALL_COMMANDS = 0x10000


def read_stages(usage, command):
	# The pipeline stage a usage's read happens in (where a barrier's destination must reach).
	if usage == 6:
		return 0x2  # draw indirect
	if usage in (11, 12):
		return 0x4  # vertex input
	if usage == 1:
		return 0x1000  # copy
	if usage == 3:
		return 0x4000  # resolve
	if usage == 16:
		return 0x400  # color attachment output
	if usage == 17:
		return 0x300  # fragment tests
	shaders = command["self"] & SHADER_STAGES
	return shaders if shaders else command["self"]


def check(graph, pending=None, graph_index=0, stages=False):
	# pending: the writes left by the graph before (--from), carried over: a resource written there and read here.
	pending = {} if pending is None else pending
	for p in pending.values():
		p["group"] = -1
	findings = []
	for gi, group in enumerate(graph["groups"]):
		barrier = group["barrier"]
		if barrier is not None:
			for rid, p in pending.items():
				if not stages or (barrier[0] & (p["command"]["self"] | ALL_COMMANDS)):
					p["visible"] |= barrier[3]
					p["reach"].append((barrier[1], barrier[3]))
		for image_id, src, dst in group["images"]:
			if image_id in pending and barrier is not None:
				p = pending[image_id]
				if not stages or (barrier[0] & (p["command"]["self"] | ALL_COMMANDS)):
					p["visible"] |= dst
					p["reach"].append((barrier[1], dst))
		writes_here = {}
		reads_here = defaultdict(list)
		for command in group["commands"]:
			for kind, rid, usage in command["uses"]:
				read, write = USAGE.get(usage, (0, 0))
				if read:
					reads_here[rid].append(command)
					p = pending.get(rid)
					if p is not None and p["group"] < gi:
						if stages:
							need = read_stages(usage, command)
							ok = any((dst_access & (read | MEMORY_READ)) and (dst_stages & (need | ALL_COMMANDS)) for dst_stages, dst_access in p["reach"])
						else:
							ok = bool(p["visible"] & (read | MEMORY_READ))
						if not ok:
							findings.append(("read not made visible", group["level"], command, rid, kind, usage, p))
				if write:
					if rid in writes_here and writes_here[rid][0] is not command:
						findings.append(("two writes in one group", group["level"], command, rid, kind, usage, None))
					writes_here[rid] = (command, usage)
		for rid, (command, usage) in writes_here.items():
			for reader in reads_here.get(rid, []):
				if reader is not command:
					findings.append(("a read and a write in one group", group["level"], reader, rid, "?", usage, {"command": command}))
			pending[rid] = {"group": gi, "graph": graph_index, "level": group["level"], "command": command, "usage": usage, "visible": 0, "reach": []}
	return findings, pending


def main():
	ap = argparse.ArgumentParser()
	ap.add_argument("log")
	ap.add_argument("--graph", type=int, default=-1, help="which dumped graph (default: the last)")
	ap.add_argument("--from", dest="first", type=int, default=None, help="check the graphs from this one to --graph as one sequence (writes carried over)")
	ap.add_argument("--all", action="store_true", help="every finding, not the first 40")
	ap.add_argument("--stages", action="store_true", help="a barrier counts for a write only if its source stages include the writer's, and for a read only if its destination stages include the read's")
	a = ap.parse_args()
	graphs = parse(a.log)
	if not graphs:
		sys.exit("no graph dump in the log")
	last = a.graph if a.graph >= 0 else len(graphs) + a.graph
	first = last if a.first is None else a.first
	pending = None
	findings = []
	for gi in range(first, last + 1):
		graph = graphs[gi]
		uses = sum(len(c["uses"]) for g in graph["groups"] for c in g["commands"])
		print("graph %d: %d commands, %d groups, %d resource uses" % (gi, graph["commands"], len(graph["groups"]), uses))
		f, pending = check(graph, pending, gi, a.stages)
		findings += [(x[0] + " (graph %d)" % gi,) + x[1:] for x in f]
	kinds = defaultdict(int)
	for f in findings:
		kinds[f[0]] += 1
	print("findings:", dict(kinds))
	for f in findings if a.all else findings[:40]:
		what, level, command, rid, kind, usage, p = f
		writer = ""
		if p is not None and "level" in p:
			writer = " written in graph %d at level %d by #%d %s [%s] as %s" % (p.get("graph", 0), p["level"], p["command"]["index"], p["command"]["type"], p["command"]["label"], USAGE_NAME.get(p["usage"], p["usage"]))
		elif p is not None:
			writer = " with #%d %s [%s]" % (p["command"]["index"], p["command"]["type"], p["command"]["label"])
		print("%s: level %d #%d %s [%s] %s%x as %s%s" % (what, level, command["index"], command["type"], command["label"], kind, rid, USAGE_NAME.get(usage, usage), writer))


if __name__ == "__main__":
	main()
