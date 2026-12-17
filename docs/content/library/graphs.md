---
title: The graphs module
summary: "`sysl.graphs` — a directed graph's strongly connected components, callees first, and its topological order or the cycle that prevents one; over a successor function or an adjacency list, iterative, in a few allocations."
weight: 58
---

**Every declaration in `sysl.graphs`, with its signature:** [the generated API page](/api/sysl-graphs/#index). This page is the argument — what the module is for, and how its pieces fit; that one is the list.

A compiler meets the same two questions about a graph again and again. *Which functions call one
another, and in what order can they be handled so that each one's callees come first?* That is the
graph's **strongly connected components** — the sets of nodes that each reach all the others — listed
so that every edge out of a component goes to one listed before it. *Can these steps be put in an
order where each comes before everything that depends on it?* That is a **topological order**, and
when there is none, the answer worth having is the cycle that prevents it.

```sysl
import sysl.graphs.components

// 0 calls 1 and 2; 1 and 2 call each other; 2 calls 3.
val calls: [][]int = [[1, 2], [2], [1, 3], []]
val c = components(calls)

println(c)
println(c.len(), c.component_of(1), c.same(1, 2))
```

```output
{3} {1 2} {0}
3 1 true
```

## A graph is a count and a successor function

There is no graph type. A graph is `n` nodes numbered `0 ..< n`, and a function that answers a
node's successors as a view: `components(n, successors)` and `topological_order(n, successors)`. A
program that has a graph has already stored it its own way — a call graph in its functions, a
control-flow graph in its blocks' terminators — and this lets it hand over the graph it has instead
of copying it into one of ours. The function is a [bare arrow](/reference/types/#function-types), so
it is monomorphized and inlined: asking it costs what reading the stored list costs.

The adjacency list `[][]int`, node `v`'s successors at `adj[v]`, is common enough to have its own
form, `components(adj)`; it is the callback form over `v -> adj[v]`.

```sysl
import sysl.graphs.components

// Each node's one successor is half of it, so every chain runs down to 0, which loops on itself.
var half: []int = [0; 6]

for v in 0..<6 do half[v] = v / 2

println(components(6, v -> half[v ..< v + 1]))
```

```output
{0} {1} {2} {3} {4} {5}
```

The function is asked about a node when the walk first reaches it and again each time it comes back
to it, so it should answer the same view each time.

## Components come callees first

`components` answers a `Components`: `c.len()` components, `c[i]` the nodes of the `i`th in
ascending order, `c.component_of(v)` the position of the one holding `v`, and `c.same(v, w)` whether
two nodes share one. **The list is in reverse topological order of the graph it condenses to**: every
edge out of a component goes to a component listed earlier. A pass that wants every function's
callees handled before it — inlining, an analysis that summarises what a function does — walks the
list from the front, and a set of mutually recursive functions arrives as one component, to be
handled together.

Every node is in exactly one component, so the components' lengths add up to `n`. A node on no
cycle is a component of one node; so is a node whose only cycle is an edge to itself.

## A topological order, or the cycle

`topological_order` answers `Ok` with every node once, each before all of its successors, or `Err`
with a `Cycle`. The cycle's `nodes` are a closed walk in path order — each node followed by one of
its successors, and the first node again at the end — so every neighbouring pair is an edge of the
graph, and printing it shows where the loop is:

```sysl
import sysl.graphs.topological_order

val steps: [][]int = [[1, 2], [3], [3], []]

println(topological_order(steps).unwrap())

val broken: [][]int = [[1], [2], [0, 3], []]

topological_order(broken) match
    Ok(order) -> println(order)
    Err(cycle) -> println(cycle)
```

```output
[0, 2, 1, 3]
cycle: 0 -> 1 -> 2 -> 0
```

**A self-loop is a cycle here**, `[v, v]`, though `components` makes the node a component of its own:
no order can put a node before itself.

```sysl
import sysl.graphs.{components, topological_order}

val g: [][]int = [[0]]

println(components(g), topological_order(g).unwrap_err())
```

```output
{0} cycle: 0 -> 0
```

The answer is the same for the same graph every time: the walk starts from node 0, then from each
node not yet reached in the order of their numbers, and takes each node's successors in the order
the function gives them.

## What it costs

Both are **O(n + e)** and **iterative**: the path being walked is a parent link and a position per
node in an array, never a call per node, so a chain of a million nodes costs no machine stack.
Every array is sized from `n` once and none grows, so the number of allocations does not depend on
the graph: `components` makes four — the three arrays of its answer and one of scratch, given back
before it returns — and `topological_order` two, the order and its scratch, plus the cycle's own
array when there is one.

A repeated edge changes nothing. **A successor outside `0 ..< n` panics**, naming the node and the
edge, as an index past the end of an array traps: it is a mistake in the graph, and there is no
answer to give for it.
