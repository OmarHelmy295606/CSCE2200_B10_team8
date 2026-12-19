# BDD engine: ITE, the computed table and equivalence (Giroum)

In the complexities below, |F| is the number of nodes in the BDD of F and n is the number of variables.

## ITE

Every Boolean operation in the engine is one function, `ite(f, g, h)`: "if f then g else h".

| Operation | As ITE |
|---|---|
| NOT f | ite(f, 0, 1) |
| f AND g | ite(f, g, 0) |
| f OR g | ite(f, 1, g) |
| f XOR g | ite(f, NOT g, g) |

It works in four steps:

1. **Terminal cases.** If f is 1 the answer is g, if f is 0 it is h, if g = h it is g, and if g = 1 and h = 0 it is f. These return at once.
2. **Computed table.** If the same three node ids were asked before, the saved answer is returned.
3. **Recursion.** The top variable v is the one at the smallest level among f, g and h. The problem is split into the half where v = 1 and the half where v = 0, and each half is solved by `ite`.
4. **Make the node.** The two halves are joined with `mk(v, low, high)`, which returns an existing node if there is one, and the answer is saved in the computed table.

## The computed table

The computed table is a `hashMap<IteKey, int>`. The key is the triple (f, g, h) and the value is the id of the result. It is different from the unique table: the unique table makes sure a *node* is stored once, and the computed table makes sure a *question* is solved once.

Without it, every call makes two more calls, so the time can grow as 2^n even when the BDD is small. With it, each different triple is solved once.

| Operation | Time |
|---|---|
| Computed table lookup or insert | O(1) on average |
| NOT | O(\|F\|) |
| AND, OR, XOR | O(\|F\| · \|G\|) |
| General ite(f, g, h) | O(\|F\| · \|G\| · \|H\|) |

The size of the BDD itself still depends on the variable order and can be exponential in n, so building an expression can be exponential in the worst case.

`fromExpression` walks the postfix from left to right with a `stack<int>` of node ids. A variable or constant is pushed, and an operator pops its operands and pushes its result. It makes one engine operation for each operator.

## The computed table and garbage collection

The garbage collector frees nodes, and the storage later reuses their ids for other nodes. An old answer such as "ite(4, 1, 5) = 7" is wrong if 7 now means a different function.

The storage has a generation number that goes up whenever nodes are freed. The engine remembers the generation in which the table was filled. Before each lookup `ite` compares the two numbers, and empties the table if they differ. The comparison is O(1), and a collection that frees nothing keeps the table.

The `bdd` and `equiv` commands call `ref` on the roots they keep, collect, and print the result. For AB + C this is `made 8, freed 3, 5 left`: the nodes for A, B and AB were only steps on the way. The numbers include the two terminals.

## Equivalence

With a fixed variable order, a reduced BDD is canonical: the same function always gives the same node id. So once both expressions are built in the same engine, checking them is `f == g`, which is O(1). The cost is in building the two BDDs, not in comparing them.

When they differ, the program also shows an input that proves it. It builds f XOR g, which is 1 exactly where the two differ, and `findOne` walks from its root to terminal 1. Every node except terminal 0 can reach terminal 1, so the walk only avoids stepping onto 0 and never goes back. It takes O(n).

Both expressions must share one `VarTable`, so that A is the same variable in both.

```
bfm equiv "(A+B)'" "A'B'"      EQUIVALENT
bfm equiv "AB+C" "A+C"         NOT EQUIVALENT
                               They differ at: A=1 B=0 C=0 (first = 0, second = 1)
```

## Design decisions and trade-offs

- **One ITE instead of a function for each operator.** There is one recursion to write and test, and all operators share one computed table. The cost is that XOR needs NOT g first, which makes extra nodes that the collector frees later.
- **The whole computed table is cleared after a collection.** Removing only the answers that mention freed nodes would keep more work, but it means checking every entry. Clearing is simple and always correct, and the cost is that some answers are computed again.
- **The computed table keeps every answer.** A fixed-size table that overwrites old answers would use less memory, but could solve the same question twice. Ours grows until the next collection that frees nodes.

## Tests

`tests/test_BDDEngine.cpp` compares the BDD built by ITE with the one from `fromTruthTable` (they must be the same id), checks every row of each function, checks that a repeated operation is a cache hit, checks equivalent and different pairs, and builds and collects repeatedly so that freed ids are reused. It ends with 98 passed, 0 failed.

## Line for the README (for Omar)

`bfm equiv "<expression1>" "<expression2>"`: checks whether two expressions are the same function, and prints an input where they differ if they are not. Example: `bfm equiv "AB+C" "A+C"`.
