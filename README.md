# Boolean Function Minimization and BDD Engine

CSCE 2200, Project B10, Team 8

A command line program that simplifies a Boolean function and then proves that the simplified function is still the same one.

- **Minimizer:** Quine-McCluskey with a greedy cover, and Petrick's method for the exact minimum.
- **BDD engine:** builds the Reduced Ordered Binary Decision Diagram of an expression, checks if two expressions are the same function, counts satisfying assignments, shrinks the diagram with sifting and exports it as a Graphviz picture.
- **Ordering experiment:** shows how the order of the variables changes the size of a BDD from linear to exponential.

The dynamic array, stack, heap, hash map, bitset and BDD storage are all written by us. No STL container is used.

## Build

You need CMake 3.10 or newer and a C++17 compiler.

```bash
cmake -S . -B build
cmake --build build
```

## Commands

| Command | What it does |
|---|---|
| `./build/bfm table "AB+C"` | prints the truth table |
| `./build/bfm minimize "AB+C"` | minimizes an expression, then checks the result with BDDs |
| `./build/bfm minimize "AB+C" -d "A'B'"` | the rows where the second expression is 1 are don't cares |
| `./build/bfm minimize -f <file>` | minimizes a file of minterms or maxterms |
| `./build/bfm equiv "AB+C" "A+C"` | checks if two expressions are the same function, and prints an input where they differ if they are not |
| `./build/bfm count "AB+C"` | counts the satisfying assignments |
| `./build/bfm bdd "AB+C"` | prints the number of nodes of the BDD |
| `./build/bfm bdd "AB+C" -order C,A,B -dot out.dot` | chooses the variable order and writes the diagram |
| `./build/bfm bdd "x1y1+x2y2+x3y3" -order x1,x2,x3,y1,y2,y3 -sift` | runs dynamic variable reordering (sifting) and prints the size and order before and after |
| `./build/bfm order-exp 10` | compares interleaved, grouped, and sifted variable orders on x1y1 + ... + xnyn, for n = 1 to 10 |

Add `-exact` at the end of any `minimize` command to also find the exact minimum covers.

To turn the diagram into a picture (needs Graphviz):

```bash
dot -Tpng out.dot -o out.png
```

### Writing an expression

| Operation | How to write it |
|---|---|
| NOT | `!A`, `~A`, or `A'` |
| AND | `AB`, `A*B`, `A&B`, or `A.B` |
| XOR | `A^B` |
| OR | `A+B` or `A\|B` |

A variable is one letter with optional digits, like `A` or `x1` (case-sensitive). Constants `0` and `1` and parentheses `(...)` are allowed. Precedence is `NOT > AND > XOR > OR`.

### Input file for `minimize -f`

1. the number of variables
2. the minterms (`m1,m3`) or the maxterms (`M0,M2`), not both
3. the don't cares (`d5,d6`), optional

```
5
m0,m2,m8,m9,m10,m14,m16,m18,m22,m30
d20,d29
```

## Example

```
$ ./build/bfm minimize -f TestCasesQM/greedy/01_greedy_not_minimal.txt -exact
...
Exact minimal expressions:
Solution 1: A'BD' + B'C' + CD + AC
Solution 2: A'C'D' + B'D + AB' + BC

Greedy cover: 5 terms, 11 literals
Exact cover:  4 terms, 9 literals
The greedy cover is not minimal for this function
```

## Tests

Run the tests from the main folder of the project, because `test_BFM` reads the files in `TestCasesQM`.

```bash
for t in build/test_*; do [ -f "$t" ] && "./$t"; done
```

Each program prints how many checks passed and failed.

## Limits

- `table` and `minimize` accept up to 20 variables. `bdd`, `equiv` and `count` accept up to 30.
- Quine-McCluskey is exponential, so a function with many variables can take very long even under the limit.
- The exact search stops after 20 million steps for one group of minterms. The program says so if that happens. It keeps up to 20 minimal solutions.

## Folders

| Folder | Content |
|---|---|
| `include/ds`, `include/ds_Bitset.h` | the data structures |
| `include`, `src` | the parser, the minimizer, the BDD engine, counting and ordering |
| `tests` | the test programs |
| `TestCasesQM` | input files for the minimizer and their expected results |
| `docs` | the design document and the report |
