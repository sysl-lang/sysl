---
title: sysl.graphs
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.graphs
summary: "Directed graphs given as a node count and the successors of each node: the strongly connected components, callees first, and a topological order or the cycle that prevents one."
---

**A graph is not a type here.** It is `n` nodes numbered `0 ..< n` and a function answering each
node's successors, because every program that has a graph already stores it its own way -- a
compiler's call graph in its functions, a control-flow graph in its blocks' terminators, a build's
dependencies in its manifest -- and a graph type would make each of them copy theirs into ours
first. The adjacency form, `[][]int`, is the one way of storing it that is common enough to be
spelled out, and it is one line over the callback form.

**The successor function is a bare arrow**, as `sort_by`'s comparison is: a bound rather than a
boxed value, so it is monomorphized and inlined, and asking it for a node's successors costs what
reading `adj[v]` costs. It answers a view rather than taking a visitor, because the walk is
iterative and has to stop in the middle of a node's successors and come back to them: a view and a
position are what it keeps, where a visitor would have to be resumed.

**Iterative, never recursive.** Both walks keep their own stack in storage sized once to `n`, so a
path a million nodes long costs four `int`s a node and no machine stack at all; a recursive walk
overflows on the first long chain a real program hands it.

**A few allocations a call, whatever the graph.** Every array is sized from `n` up front and none
grows: `components` makes four, `topological_order` two, so a graph of a million nodes and one of
three cost the same number of allocations.

## Index

[`components`](#components) [`components`](#components-1) [`topological_order`](#topological_order) [`topological_order`](#topological_order-1) [`Components`](#components-2) [`Cycle`](#cycle) [Display for Components](#display-for-components) [Display for Cycle](#display-for-cycle) [Index for Components](#index-for-components)

## Functions

### `components`

```sysl
components(n: int, successors: int -> []const int) -> Components
```

The strongly connected components of the graph of `n` nodes `0 ..< n` whose node `v` has the
successors `successors(v)`, callees first (see `Components`).

**Tarjan's algorithm, kept iterative**: the path being walked is a parent link and a position per
node, not a call per node, so the depth of the graph costs no machine stack. O(n + e) time, and
four allocations of O(n) whatever the edges.

`successors` is asked once for each node and again each time the walk comes back to that node from
one of its successors, so it should answer what reading a stored list answers, and answer the same
every time. A self-loop makes a component of one node like any other; a repeated edge changes
nothing. **A successor outside `0 ..< n` panics**, naming the node and the edge: it is a mistake in
the graph, as an index past the end is in an array, and there is no answer to give for it.

### `components`

```sysl
components(adjacency: []const []int) -> Components
```

`components` over an adjacency list: node `v`'s successors are `adjacency[v]`.

### `topological_order`

```sysl
topological_order(n: int, successors: int -> []const int) -> Result[[]int, Cycle]
```

The nodes of the graph of `n` nodes in an order that puts every node before each of its
successors, or the `Cycle` that shows there is none.

A depth-first walk, kept iterative as `components`' is: each node is placed once every node it
reaches has been, so the reverse of that placing is the order. Among the orders a graph has, this is
the one the walk finds from node 0 up, so the same graph always answers the same order. O(n + e)
time and two allocations of O(n) on success; a cycle costs one more, of its own length.

**A self-loop is a cycle** here, `[v, v]`, though it is a component of one node to `components`:
no order puts a node before itself. A repeated edge changes nothing, and a successor outside
`0 ..< n` panics as it does in `components`.

### `topological_order`

```sysl
topological_order(adjacency: []const []int) -> Result[[]int, Cycle]
```

`topological_order` over an adjacency list: node `v`'s successors are `adjacency[v]`.

## Types

### `Components`

```sysl
struct Components
    private nodes: []int
    private starts: []int
    private of: []int
```

The strongly connected components of a graph, in reverse topological order of the graph they
condense to: **every edge out of a component goes to one that comes earlier**, so a component comes
after everything it reaches -- a function after its callees -- and a pass that wants callees first
walks them from the front.

Each component is the list of its nodes in ascending order, read as `c[i]`, and `c.component_of(v)`
is the position of the component holding `v`. Every node is in exactly one component, so the lengths
of the components add up to the number of nodes.

| Member | Signature | Description |
|---|---|---|
| `len` | `len(self) -> usize` | How many components there are: at least one for each node there is, counted once per cycle. |
| `is_empty` | `is_empty(self) -> bool` | Whether there are none, which is true only of the graph of no nodes. |
| `component_of` | `component_of(self, v: int) -> usize` | The position in this list of the component holding node `v`; `v` must be one of the graph's. |
| `same` | `same(self, v: int, w: int) -> bool` | Whether `v` and `w` are in one component: each reaches the other. |

### `Cycle`

```sysl
struct Cycle
    nodes: []int
```

Why a graph has no topological order: a cycle in it. `nodes` is the cycle as a closed walk, each
node followed by one of its successors and the first node repeated last -- `[2, 5, 3, 2]` -- so a
self-loop is `[v, v]`, and every pair of neighbours in the list is an edge of the graph.

## Implementations

### Display for Components

```sysl
impl Display for Components
```

Every component's nodes in braces, in the order the components are listed: `{3} {0 1 2}`.

### Display for Cycle

```sysl
impl Display for Cycle
```

The walk with arrows, `cycle: 2 -> 5 -> 3 -> 2`.

### Index for Components

```sysl
impl Index[usize, []const int] for Components
```

The `i`th component's nodes, in ascending order.
