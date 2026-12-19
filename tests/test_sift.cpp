#include <iostream>
#include <string>
#include "../include/BDDEngine.h"
#include "../include/BDDOrder.h"
#include "../include/Expression.h"
using namespace std;

int passed = 0;
int failed = 0;

void check(bool ok, const string& name) {
    if (ok) {
        passed++;
    } else {
        failed++;
        cout << "FAILED: " << name << endl;
    }
}

// checks that evaluating the BDD root matches the truth table on every row
bool matchesTruthTable(const BDDStorage& store, int root, const Bitset& tt) {
    for (int r = 0; r < tt.size(); r++) {
        if (store.evaluate(root, r) != tt.test(r))
            return false;
    }
    return true;
}

int main() {
    // 1. Initial level arrays and helpers
    {
        BDDStorage store(4);
        check(store.levelOfVar(0) == 0 && store.levelOfVar(3) == 3, "initial levelOf matches var numbers");
        check(store.varAtLevel(0) == 0 && store.varAtLevel(3) == 3, "initial varAt matches level numbers");
        check(store.level(0) == 4 && store.level(1) == 4, "terminals sit at level n");

        int a = store.variable(0);
        int c = store.variable(2);
        check(store.level(a) == 0, "variable 0 node starts at level 0");
        check(store.level(c) == 2, "variable 2 node starts at level 2");
        check(store.nodesWithVar(0) == 1 && store.nodesWithVar(1) == 0 && store.nodesWithVar(2) == 1,
              "nodesWithVar counts live nodes per variable");
    }

    // 2. Swapping b and c in ab + cd: 6 -> 8 -> 6, and truth table stays identical
    {
        VarTable vars;
        Expression expr;
        expr.parse("ab + cd", vars);
        Bitset tt = expr.truthTable(vars.size());

        BDDStorage store(4);
        int root = store.fromTruthTable(tt);
        store.ref(root);

        check(store.liveNodes() == 6, "ab + cd starts with 4 + 2 = 6 live nodes");
        check(matchesTruthTable(store, root, tt), "ab + cd matches truth table before swap");

        // swap level 1 (b) and level 2 (c)
        store.swapLevels(1);
        check(store.varAtLevel(1) == 2 && store.varAtLevel(2) == 1, "swapLevels(1) swaps b and c in varAt");
        check(store.levelOfVar(1) == 2 && store.levelOfVar(2) == 1, "swapLevels(1) updates levelOf for b and c");
        check(store.liveNodes() == 8, "ab + cd after swapping b and c has 6 + 2 = 8 live nodes");
        check(matchesTruthTable(store, root, tt), "ab + cd still matches every row after swap");

        // building the same truth table after swapping gives the exact same root id
        int rebuilt = store.fromTruthTable(tt);
        check(rebuilt == root, "fromTruthTable after swap returns the same root id");

        // swap back: should return to 4 + 2 = 6 nodes
        store.swapLevels(1);
        check(store.liveNodes() == 6, "swapping b and c back returns to 4 + 2 = 6 live nodes");
        check(matchesTruthTable(store, root, tt), "ab + cd still matches every row after swapping back");
    }

    // 3. Multiple roots stay valid across a sequence of swaps
    {
        VarTable vars;
        Expression e1, e2;
        e1.parse("ab + cd", vars);
        e2.parse("a'c + bd", vars);
        Bitset tt1 = e1.truthTable(vars.size());
        Bitset tt2 = e2.truthTable(vars.size());

        BDDStorage store(4);
        int r1 = store.fromTruthTable(tt1);
        int r2 = store.fromTruthTable(tt2);
        store.ref(r1);
        store.ref(r2);

        int swaps[] = {0, 2, 1, 0, 1, 2, 1};
        bool allOk = true;
        for (int i = 0; i < 7; i++) {
            store.swapLevels(swaps[i]);
            if (!matchesTruthTable(store, r1, tt1) || !matchesTruthTable(store, r2, tt2))
                allOk = false;
            if (store.fromTruthTable(tt1) != r1 || store.fromTruthTable(tt2) != r2)
                allOk = false;
        }
        check(allOk, "two roots evaluate identically and match fromTruthTable after a sequence of swaps");
    }

    // 4. Sifting x1y1 + x2y2 + x3y3 + x4y4 built in bad order (32 -> 10)
    {
        VarTable vars;
        Expression expr;
        parseBDDExpression("x1y1 + x2y2 + x3y3 + x4y4", vars, expr, "x1,x2,x3,x4,y1,y2,y3,y4");
        Bitset tt = expr.truthTable(vars.size());

        BDDEngine engine(vars.size());
        int root = engine.fromExpression(expr);
        engine.storage().ref(root);
        engine.storage().collectGarbage();

        check(engine.storage().liveNodes() == 32, "4-pair bad order starts at 32 live nodes");

        int afterSift = engine.sift();
        check(afterSift == 10, "sifting 4-pair bad order shrinks it to 10 live nodes");
        check(engine.storage().liveNodes() == 10, "liveNodes() equals the size returned by sift()");
        check(matchesTruthTable(engine.storage(), root, tt), "4-pair function is unchanged on all 256 rows after sift");

        // check that every xi sits right next to its yi
        bool paired = true;
        for (int i = 0; i < 4; i++) {
            int lx = engine.storage().levelOfVar(i);     // x1..x4 are vars 0..3
            int ly = engine.storage().levelOfVar(i + 4); // y1..y4 are vars 4..7
            int diff = lx - ly;
            if (diff < 0) diff = -diff;
            if (diff != 1) paired = false;
        }
        check(paired, "after sifting, every xi is adjacent to its yi");

        // building the same expression again with ITE after sifting should still return the same root
        int rebuilt = engine.fromExpression(expr);
        check(rebuilt == root, "ITE after sifting still returns the same root id");
    }

    cout << passed << " passed, " << failed << " failed" << endl;
    if (failed == 0)
        return 0;
    else
        return 1;
}