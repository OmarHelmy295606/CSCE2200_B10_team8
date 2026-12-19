#include <iostream>
#include <string>
#include <stdexcept>
#include "../include/BDDEngine.h"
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

// reads a postfix string with one character per token (A is variable 0):
//   A-Z variable, 0 1 constants, ' NOT, & AND, | OR, ^ XOR
// so the engine is tested without depending on the parser
vec<PostfixToken> parsePostfix(const string& text) {
    vec<PostfixToken> out;
    for (size_t i = 0; i < text.size(); i++) {
        char c = text[i];
        if (c >= 'A' && c <= 'Z') out.push_back(PostfixToken(PostfixToken::VAR, c - 'A'));
        else if (c == '0' || c == '1') out.push_back(PostfixToken(PostfixToken::CONST, c - '0'));
        else if (c == '\'') out.push_back(PostfixToken(PostfixToken::NOT));
        else if (c == '&') out.push_back(PostfixToken(PostfixToken::AND));
        else if (c == '|') out.push_back(PostfixToken(PostfixToken::OR));
        else if (c == '^') out.push_back(PostfixToken(PostfixToken::XOR));
        else throw invalid_argument("unknown character in the test postfix");
    }
    return out;
}

// the number of variables the postfix needs (the largest index + 1)
int variablesUsed(const vec<PostfixToken>& p) {
    int n = 0;
    for (size_t i = 0; i < p.size(); i++)
        if (p[i].kind == PostfixToken::VAR && p[i].value + 1 > n) n = p[i].value + 1;
    return n;
}

// evaluates a postfix string on one row without any BDD (variable 0 is the MSB of the row)
bool evalPostfix(const string& text, int n, int row) {
    vec<PostfixToken> p = parsePostfix(text);
    stack<bool> s;
    for (size_t i = 0; i < p.size(); i++) {
        PostfixToken t = p[i];
        if (t.kind == PostfixToken::VAR) s.push((row >> (n - 1 - t.value)) & 1);
        else if (t.kind == PostfixToken::CONST) s.push(t.value == 1);
        else if (t.kind == PostfixToken::NOT) s.push(!s.pop());
        else {
            bool b = s.pop();
            bool a = s.pop();
            if (t.kind == PostfixToken::AND) s.push(a && b);
            else if (t.kind == PostfixToken::OR) s.push(a || b);
            else s.push(a != b);
        }
    }
    return s.pop();
}

Bitset truthTableOf(const string& text, int n) {
    Bitset tt(1 << n);
    for (int r = 0; r < (1 << n); r++)
        if (evalPostfix(text, n, r)) tt.set(r);
    return tt;
}

int buildPostfix(BDDEngine& e, const string& text) {
    return e.fromExpression(parsePostfix(text));
}

// true if the BDD gives the same value as the expression on every row
bool sameOnAllRows(BDDEngine& e, int root, const string& text) {
    int n = e.numVars();
    for (int r = 0; r < (1 << n); r++)
        if (e.storage().evaluate(root, r) != evalPostfix(text, n, r)) return false;
    return true;
}

int rowOf(const vec<int>& a) {
    int r = 0;
    for (size_t i = 0; i < a.size(); i++) r = (r << 1) | a[i];
    return r;
}

int main() {
    // ---------- terminal cases of ite ----------
    {
        BDDEngine e(3);
        int a = e.storage().variable(0);
        int b = e.storage().variable(1);
        check(e.ite(1, a, b) == a, "ite(1, g, h) = g");
        check(e.ite(0, a, b) == b, "ite(0, g, h) = h");
        check(e.ite(a, b, b) == b, "ite(f, g, g) = g");
        check(e.ite(a, 1, 0) == a, "ite(f, 1, 0) = f");
        check(e.cacheHits() == 0 && e.cacheMisses() == 0, "terminal cases do not touch the cache");
    }

    // ---------- single operations ----------
    {
        BDDEngine e(2);
        int a = e.storage().variable(0);
        int b = e.storage().variable(1);
        check(e.bddNot(a) == e.storage().notvariable(0), "NOT A is the node (A, 1, 0)");
        check(e.bddNot(e.bddNot(a)) == a, "NOT NOT A = A");
        check(e.bddAnd(a, 0) == 0 && e.bddAnd(a, 1) == a, "A AND 0 = 0, A AND 1 = A");
        check(e.bddOr(a, 1) == 1 && e.bddOr(a, 0) == a, "A OR 1 = 1, A OR 0 = A");
        check(e.bddXor(a, a) == 0, "A XOR A = 0");
        check(e.bddOr(a, e.bddNot(a)) == 1, "A OR NOT A = 1");
        check(e.bddAnd(a, b) == e.bddAnd(b, a), "AND is commutative (same node)");
        check(e.bddXor(a, b) == e.bddXor(b, a), "XOR is commutative (same node)");
    }

    // ---------- ITE gives the same node as fromTruthTable ----------
    {
        const char* exprs[] = {
            "AB&C|",            // AB + C
            "AB&A'C&|",         // AB + A'C (a multiplexer)
            "AB&AC&|BC&|",      // majority of 3
            "AB^C^D^",          // parity of 4
            "AB|'CD&|",         // (A+B)' + CD
            "AD&B'C&|E^",       // (AD + B'C) xor E
            "AA'&",             // contradiction
            "AA'|B&",           // B written the long way
            "1A&",              // A with a constant
            "AB&CD&|EF&|GH&|",  // 8 variables, four products
        };
        int count = sizeof(exprs) / sizeof(exprs[0]);
        for (int i = 0; i < count; i++) {
            string s = exprs[i];
            vec<PostfixToken> p = parsePostfix(s);
            int n = variablesUsed(p);
            BDDEngine e(n);
            int fromIte = e.fromExpression(p);
            int fromTable = e.storage().fromTruthTable(truthTableOf(s, n));
            check(fromIte == fromTable, s + ": ITE and fromTruthTable give the same node");

            bool rowsOk = true;
            for (int r = 0; r < (1 << n); r++)
                if (e.storage().evaluate(fromIte, r) != evalPostfix(s, n, r)) rowsOk = false;
            check(rowsOk, s + ": the BDD evaluates like the expression on every row");
        }
    }

    // ---------- the computed table ----------
    {
        BDDEngine e(4);
        int f = buildPostfix(e, "AB&C|");
        int g = buildPostfix(e, "CD^");
        long long hitsBefore = e.cacheHits();
        long long missesBefore = e.cacheMisses();
        int first = e.bddAnd(f, g);
        long long missesAfterFirst = e.cacheMisses();
        check(missesAfterFirst > missesBefore, "a new operation is a cache miss");
        long long hitsAfterFirst = e.cacheHits();
        int second = e.bddAnd(f, g);
        check(second == first, "repeating the operation gives the same node");
        check(e.cacheHits() == hitsAfterFirst + 1, "repeating the operation is one cache hit");
        check(e.cacheMisses() == missesAfterFirst, "repeating the operation adds no miss");
        check(e.cacheHits() >= hitsBefore, "hits never go down");

        // building the same expression again only hits the cache
        long long m = e.cacheMisses();
        int f2 = buildPostfix(e, "AB&C|");
        check(f2 == f, "building the same expression twice gives the same node");
        check(e.cacheMisses() == m, "building it again has no misses");

        e.clearCache();
        check(e.cacheSize() == 0 && e.cacheHits() == 0 && e.cacheMisses() == 0, "clearCache empties the table");
        check(e.bddAnd(f, g) == first, "after clearCache the result is still the same node");
    }

    // ---------- equivalence ----------
    {
        const char* same[][2] = {
            {"AB&'", "A'B'|"},              // De Morgan
            {"AB|'", "A'B'&"},              // De Morgan
            {"ABC|&", "AB&AC&|"},           // distributive
            {"AB^", "AB'&A'B&|"},           // XOR definition
            {"AB&A'C&|BC&|", "AB&A'C&|"},   // consensus
            {"AAB&|", "A"},                 // absorption
            {"AB^C^", "CA^B^"},             // XOR in another order
        };
        for (int i = 0; i < 7; i++) {
            string x = same[i][0], y = same[i][1];
            BDDEngine e(3);
            int f = buildPostfix(e, x);
            int g = buildPostfix(e, y);
            check(e.equivalent(f, g), x + " and " + y + " are equivalent");
            vec<int> a;
            check(!e.findOne(e.bddXor(f, g), a), x + " and " + y + ": their XOR has no 1");
        }

        const char* different[][2] = {
            {"AB|", "AB^"},
            {"AB&C|", "ABC|&"},
            {"A", "B"},
            {"AB&AC&|BC&|", "AB^C^"},
            {"AB&", "0"},
        };
        for (int i = 0; i < 5; i++) {
            string x = different[i][0], y = different[i][1];
            BDDEngine e(3);
            int f = buildPostfix(e, x);
            int g = buildPostfix(e, y);
            check(!e.equivalent(f, g), x + " and " + y + " are not equivalent");
            vec<int> a;
            bool found = e.findOne(e.bddXor(f, g), a);
            check(found, x + " and " + y + ": findOne finds an input");
            int r = rowOf(a);
            check(found && evalPostfix(x, 3, r) != evalPostfix(y, 3, r),
                  x + " and " + y + ": the two differ on that input");
        }
    }

    // ---------- findOne ----------
    {
        BDDEngine e(3);
        vec<int> a;
        check(!e.findOne(0, a), "findOne(0) finds nothing");
        check(e.findOne(1, a) && a.size() == 3, "findOne(1) gives an input of 3 variables");
        int f = buildPostfix(e, "A'BC'&&");
        check(e.findOne(f, a) && a[0] == 0 && a[1] == 1 && a[2] == 0, "findOne(A'BC') is 010");
        int g = buildPostfix(e, "AB&C&");
        check(e.findOne(g, a) && rowOf(a) == 7, "findOne(ABC) is 111");
    }

    // ---------- malformed postfix ----------
    {
        BDDEngine e(2);
        bool threw = false;
        try { buildPostfix(e, "A&"); } catch (const invalid_argument&) { threw = true; }
        check(threw, "an operator without two operands is rejected");
        threw = false;
        try { buildPostfix(e, "AB"); } catch (const invalid_argument&) { threw = true; }
        check(threw, "two values with no operator are rejected");
        threw = false;
        try { buildPostfix(e, "AC&"); } catch (const invalid_argument&) { threw = true; }
        check(threw, "a variable past numVars is rejected");
    }

    // ---------- expressions from the real parser ----------
    {
        VarTable vars;
        Expression x, y, z;
        check(x.parse("(A+B)'", vars) && y.parse("A'B'", vars) && z.parse("A^B", vars), "the expressions parse");
        BDDEngine e(vars.size());
        int f = e.fromExpression(x);
        check(f == e.fromExpression(y), "(A+B)' and A'B' give the same node");
        check(f != e.fromExpression(z), "(A+B)' and A^B give different nodes");
        check(f == buildPostfix(e, "AB|'"), "the parser and the postfix tokens give the same node");
    }

    // ---------- garbage collection ----------
    {
        // the example of the design: AB + C makes 8 nodes and keeps 5
        BDDEngine e(3);
        int f = buildPostfix(e, "AB&C|");
        e.storage().ref(f);
        check(e.storage().liveNodes() == 8, "AB + C makes 8 nodes");
        check(e.cacheSize() > 0, "building fills the computed table");
        long long hits = e.cacheHits(), misses = e.cacheMisses();

        check(e.storage().collectGarbage() == 3, "AB + C: 3 nodes are freed");
        check(e.storage().liveNodes() == 5, "AB + C: 5 nodes are left");
        check(sameOnAllRows(e, f, "AB&C|"), "the kept root is still AB + C after the collection");

        check(buildPostfix(e, "AB&C|") == f, "building AB + C again gives the same root");
        check(e.cacheMisses() > misses, "the old answers are not used after a collection");
        check(e.cacheHits() >= hits, "the collection does not reset the counters");
    }
    {
        // a collection that frees nothing keeps the computed table
        BDDEngine e(2);
        int a = e.storage().variable(0), b = e.storage().variable(1);
        e.storage().ref(a);
        e.storage().ref(b);
        int f = e.bddAnd(a, b);
        e.storage().ref(f);
        check(e.storage().collectGarbage() == 0, "nothing is freed when every node is kept");
        long long hits = e.cacheHits();
        check(e.bddAnd(a, b) == f && e.cacheHits() == hits + 1, "then the computed table is still used");
    }
    {
        // build, collect and build again: the freed ids are reused for other functions,
        // so any old answer left in the computed table would give a wrong node here
        const char* exprs[] = {
            "AB&C|", "AB^C^D^", "AB|CD|&", "AB&AC&|BC&|", "CD&A'|", "AD^B'C&|",
            "DC&B&A&", "AB|'CD&|", "BD^A&C|", "AB&CD&^"
        };
        int count = sizeof(exprs) / sizeof(exprs[0]);
        BDDEngine e(4);
        int kept = buildPostfix(e, "AC^B&D|");
        e.storage().ref(kept);

        bool rowsOk = true, rootsOk = true, keptOk = true, reused = false;
        for (int round = 0; round < 5; round++) {
            for (int i = 0; i < count; i++) {
                int before = e.storage().size();
                int f = buildPostfix(e, exprs[i]);
                if (e.storage().generation() > 0 && e.storage().size() == before) reused = true;
                e.storage().ref(f);
                if (!sameOnAllRows(e, f, exprs[i])) rowsOk = false;
                if (e.storage().fromTruthTable(truthTableOf(exprs[i], 4)) != f) rootsOk = false;
                e.storage().deref(f);
                e.storage().collectGarbage();
                if (!sameOnAllRows(e, kept, "AC^B&D|")) keptOk = false;
            }
        }
        check(rowsOk, "every function is right after many collections");
        check(rootsOk, "ITE and fromTruthTable still give the same node after many collections");
        check(keptOk, "the kept function never changes");
        check(reused, "freed nodes are reused");
        check(e.storage().liveNodes() == e.storage().countReachable(kept), "only the kept function is left");

        e.storage().deref(kept);
        e.storage().collectGarbage();
        check(e.storage().liveNodes() == 2, "with no kept root only the terminals are left");
    }

    cout << passed << " passed, " << failed << " failed" << endl;
    return failed == 0 ? 0 : 1;
}
