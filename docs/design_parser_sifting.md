# Heap, Expression Parser, and Dynamic Variable Reordering (Mohamed / mkmdroid)

In the complexities below, `L` is the length of the expression (number of tokens), `n` is the number of variables, `k` is the number of elements in the heap, and `N` is the number of node slots in `BDDStorage`.

## Max-Heap (`include/ds/heap.hpp`, `src/heap.cpp`)

`heap<type>` is a template binary max-heap stored inside our custom dynamic array `vec<type>`. It uses 1-based indexing by pushing one dummy element at index 0 in the constructor, so for any node at index `i`:

- parent is at `i / 2`
- left child is at `2 * i`
- right child is at `2 * i + 1`

`push` appends the new element at the end of the array and restores the heap property with `upheap`. `pop` saves `a[1]`, moves the last element to index 1, removes the back element, and restores the heap property with `downheap`.

The heap is shared across both halves of the project: Quine–McCluskey uses it for the greedy cover and sorting, and `BDDEngine::sift()` uses it to pick variables with the most live nodes first.

| Operation | Time |
|---|---|
| `push(val)` | O(log k) |
| `pop()` | O(log k) |
| `top()`, `size()`, `empty()` | O(1) |

## Expression Parser (`include/Expression.h`, `src/Expression.cpp`)

The parser turns a Boolean expression string such as `AB + A'C + BC` or `x1y1 + x2y2` into a postfix token list (`vec<Token>`), evaluates it on truth-table rows, and feeds the same postfix tokens to `BDDEngine::fromExpression`.

### Variable Table (`VarTable`)

`VarTable` maps between variable names and integer indices `0, 1, ..., n - 1` in order of first appearance. It stores two custom structures:

- `vec<std::string> names`: index to name in O(1)
- `hashMap<std::string, int> indexMap`: name to index in O(1) average

Variable `0` is the most significant bit in truth-table row numbers and starts at level `0` (the top) in the BDD.

### Tokenizing and Implicit AND

`tokenize` scans the input string in one pass, skipping spaces. A variable is one letter followed by zero or more digits (so `A0` is one variable, while `AB` and `x1y1` split into two variables). Supported operators are:

| Operator | Symbols | Precedence |
|---|---|---|
| NOT | `!`, `~` (prefix), `'` (postfix) | 4 (highest) |
| AND | `*`, `&`, `.`, or implicit (`AB`, `A'C`, `A(B+C)`) | 3 |
| XOR | `^` | 2 |
| OR | `+`, `\|` | 1 (lowest) |

Whenever a token that ends an operand (variable, constant, `)`, or `'`) is immediately followed by a token that starts an operand (variable, constant, `(`, or prefix `!`/`~`), `tokenize` inserts an implicit `TOK_AND` token between them.

### Shunting-Yard (`toPostfix`)

`toPostfix` converts infix tokens into `postfixList` using our custom `stack<Token>` (`opStack`).

1. Variables and constants go straight to `postfixList`.
2. Postfix `'` immediately emits a `TOK_NOT` to `postfixList`. Prefix `!` / `~` and `(` are pushed onto `opStack`.
3. A binary operator (`AND`, `XOR`, `OR`) pops all operators from `opStack` with higher or equal precedence (stopping at `(`) into `postfixList`, then pushes itself.
4. `)` pops operators into `postfixList` until the matching `(` is removed.
5. An `expectOperand` flag catches syntax errors (missing operands, trailing operators, empty parentheses, unmatched parentheses) and stores a readable message in `errorMsg`.

### Evaluation and Truth Table

- `evaluate(row, numVars)` walks `postfixList` left to right using `stack<bool>`. For a variable `v`, it reads bit `(row >> (numVars - 1 - v)) & 1`. Operators pop 1 or 2 booleans and push the result.
- `truthTable(numVars)` loops over all `2^n` rows (up to `n = 20`) and sets each row that evaluates to `1` inside a `Bitset`.
- `runTable` prints the full truth table and the list of minterms for `bfm table`.

| Operation | Time |
|---|---|
| `VarTable::add` / `indexOf` | O(1) average |
| `tokenize` | O(L) average |
| `toPostfix` (shunting-yard) | O(L) |
| `evaluate` (one row) | O(L) |
| `truthTable` (all rows) | O(2^n · L) |

## Dynamic Variable Reordering: Sifting (`BDDStorage`, `BDDEngine`)

The size of a BDD depends heavily on the variable order. For `x1y1 + ... + xnyn`, the interleaved order `x1, y1, ..., xn, yn` uses `2n + 2` nodes, while the grouped order `x1, ..., xn, y1, ..., yn` uses `2^(n+1)` nodes (for `n = 15`, 32 nodes vs. 65,536 nodes). Trying every permutation is impossible because there are `n!` orders, so we implemented Rudell's sifting heuristic.

### Variable Number vs. Level (`BDDStorage`)

Reordering moves variables to different rows without changing their variable IDs or truth-table bit positions. `BDDStorage` keeps two inverse `vec<int>` arrays:

- `levelOf[v]`: the current row (level) of variable `v`
- `varAt[l]`: the variable currently sitting at level `l`

At construction, `levelOf[i] = i` and `varAt[i] = i`. Terminals `0` and `1` always sit at level `n`.

Every operation that compares vertical order uses `level(id)` instead of `getVar(id)`:
- `mk(v, l, h)` asserts `level(l) > levelOf[v]` and `level(h) > levelOf[v]`.
- `fromTruthTable(tt)` calls a recursive helper `fromTruthTableRec(tt, lev, row)` that branches on `varAt[lev]` at each level so truth-table construction matches the current variable order.
- `BDDEngine::ite` picks the top variable using `store.level(id)` and `store.varAtLevel(top)`.
- `evaluate` still extracts `(row >> (n - 1 - var)) & 1` by variable number, which remains valid in any order.

### Adjacent Level Swap (`BDDStorage::swapLevels(int l)`)

`swapLevels(l)` swaps variable `x = varAt[l]` with variable `y = varAt[l + 1]` directly below it:

1. Call `collectGarbage()` so dead nodes are not processed.
2. Scan for all live `x`-nodes that have at least one child at variable `y`. Any `x`-node whose children skip `y`, and all nodes above level `l` or below level `l + 1`, stay valid without changes.
3. Swap `x` and `y` in `varAt` and `levelOf` before calling `mk`.
4. Rewrite each affected `x`-node **in place** (keeping the same node ID `id`):
   - Split its children `f0` and `f1` on `y` into `f00, f01` and `f10, f11` (a child that does not test `y` provides itself for both branches).
   - Remove the old triple from `uniqueTable`.
   - Build `newLow = mk(x, f00, f10)` and `newHigh = mk(x, f01, f11)`.
   - Update reference counts (`refs[newLow]++`, `refs[newHigh]++`, `refs[f0]--`, `refs[f1]--`).
   - Store `nodes[id] = BDDNode(y, newLow, newHigh)` and re-insert `(nodes[id], id)` into `uniqueTable`.
5. Call `collectGarbage()` so old `y`-nodes whose reference count dropped to `0` are freed immediately and `liveNodes()` reflects the true new size.

Because every rewritten node keeps its ID, all parent nodes above level `l` and all external root IDs held by the caller stay valid without modification.

### Sifting (`BDDEngine::sift()`)

1. Run `store.collectGarbage()`.
2. Push every variable `v` into a max-`heap<SiftVar>` keyed by `store.nodesWithVar(v)` so variables with more live nodes are sifted first.
3. For each variable popped from the heap:
   - Record its starting level `bestPos` and `bestSize = store.liveNodes()`.
   - Swap it step by step down to level `n - 1`, then step by step up to level `0`, updating `bestPos` and `bestSize` whenever `store.liveNodes()` is smaller.
   - Swap it back to `bestPos`.
4. Clear the ITE `computed` table and sync `computedGeneration = store.generation()` so no stale cache entries survive reordering.

### Integration with Counting, DOT Export, CLI, and Ordering Experiment

- `src/BDDCount.cpp`: replaced `store.getVar(...)` with `store.level(...)` when computing skipped variables and the root level so `satCount` stays unchanged before and after sifting.
- `src/BDDEngine.cpp` (`writeDot`): groups nodes into Graphviz `rank=same` rows using `store.level(id)` while labeling nodes with `vars.name(store.getVar(id))`.
- `main.cpp` (`runBDD`): added `-sift` (combinable with `-order` and `-dot`), protects the root with `ref(root)`, prints the node count and variable order before and after sifting, and exports the sifted BDD if `-dot` is given.
- `src/BDDOrder.cpp` (`order-exp`): added a `Sifted` column that runs `engine.sift()` on the grouped BDD after recording its original size. For `n = 1` to `15`, sifting shrinks every grouped BDD back to the linear interleaved size (e.g., `16 -> 8` at `n = 3`, `32 -> 10` at `n = 4`, and `65536 -> 32` at `n = 15`).

| Operation | Time |
|---|---|
| `level`, `levelOfVar`, `varAtLevel` | O(1) |
| `nodesWithVar(v)` | O(N) |
| `fromTruthTable` | O(2^n) average |
| `swapLevels(l)` | O(N) average |
| `sift()` | O(n log n) heap ops + at most 3n(n - 1) level swaps |

## Design Decisions and Trade-offs

- **1-based heap indexing with a dummy slot at index 0.** Keeping index 0 unused makes parent and child index arithmetic (`k / 2`, `2 * i`, `2 * i + 1`) clean and less error-prone, at the small cost of one extra default-constructed element in `vec`.
- **Single-letter plus digits variable names.** Reading one letter and optional digits lets users write `AB + A'C` and `x1y1 + x2y2` naturally with implicit AND. The trade-off is that multi-letter names like `in1` are parsed as `i * n1` rather than one variable.
- **In-place node rewriting in `swapLevels`.** Overwriting each affected `x`-node at its own ID means no parent above level `l` and no external root handle needs to be updated. The trade-off is that unused `y`-nodes stay around until garbage collection runs, which is why `swapLevels` relies on reference counting and calls `collectGarbage()`.
- **Greedy sifting ordered by a max-heap instead of exhaustive search.** Sifting tests O(n^2) adjacent swaps instead of all `n!` variable orders, making it fast even at 30 variables (`order-exp 15` sifts 65,536 nodes down to 32). The trade-off is that it is a heuristic and is not guaranteed to find the global optimum on every possible Boolean function, though on `x1y1 + ... + xnyn` it matches the optimal interleaved size for every `n`.

## Tests

- `tests/test_ds_Heap.cpp`: tests empty/size checks, `push`, `pop`, `top`, duplicates, and exception handling (13 passed, 0 failed).
- `tests/test_Expression.cpp`: tests `VarTable`, implicit AND, operator precedence, prefix/postfix NOT, parentheses, error reporting, and truth tables (45 passed, 0 failed).
- `tests/test_sift.cpp`: tests initial level arrays, swapping `b` and `c` in `ab + cd` (`6 -> 8 -> 6`), multi-root swaps with `fromTruthTable` canonicity, sifting 4-pair bad order (`32 -> 10` with every `xi` adjacent to `yi`), and ITE after sifting (22 passed, 0 failed).
- `tests/test_BDDCount.cpp`: verified `satCount` stays identical after swapping `C` above `A` (15 passed, 0 failed).
- `tests/test_BDDOrder.cpp`: verified the `Sifted` column equals the `Interleaved` size for `n = 1..15` (39 passed, 0 failed).