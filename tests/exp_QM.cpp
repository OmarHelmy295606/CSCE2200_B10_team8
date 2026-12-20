#include <iostream>
#include <string>
#include <chrono>
#include "../include/BooleanFunctionMinimizer.h"
#include "../include/BDDEngine.h"
using namespace std;

// The experiments of the QM part of the report. This is not a test, it only prints numbers:
// 1. how many times the greedy cover is not minimal on random functions
// 2. how the number of prime implicants and the time grow with the number of variables

// a small random generator (xorshift) with a fixed start, so every run uses the same functions
unsigned int state = 2200;
unsigned int nextRandom() {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

// every row is 0 or 1 with the same chance
Bitset randomTable(int n) {
    Bitset table(1 << n);
    for (int r = 0; r < (1 << n); r++)
        if ((nextRandom() >> 16) & 1) table.set(r);
    return table;
}

vec<string> namesOf(int n) {
    vec<string> names;
    for (int i = 0; i < n; i++) names.push_back(string(1, char('A' + i)));
    return names;
}

// true if the expression is the same function as the table (compared with BDDs)
bool sameFunction(const string& expression, const Bitset& table, int n) {
    VarTable vars;
    vec<string> names = namesOf(n);
    for (int i = 0; i < n; i++) vars.add(names[i]);
    Expression parsed;
    if (!parsed.parse(expression, vars)) return false;
    BDDEngine engine(n);
    return engine.fromExpression(parsed) == engine.storage().fromTruthTable(table);
}

void greedyAgainstExact() {
    const int functions = 400;
    cout << "Greedy against exact, " << functions << " random functions for every n\n";
    cout << "n  more terms  same terms but more literals  wrong covers  not proven\n";
    for (int n = 4; n <= 6; n++) {
        int more_terms = 0, more_literals = 0, wrong = 0, not_proven = 0;
        for (int k = 0; k < functions; k++) {
            Bitset table = randomTable(n);
            Bitset dont_cares(1 << n);
            BFM f;
            f.loadTruthTable(table, dont_cares, namesOf(n));
            f.generatePrimeImplicants();
            f.generateEPIs();
            f.greedyCover();
            f.row_col_dominance();
            f.Petriks_Method();
            f.generateExpressions();

            if (f.solutionSize() > f.exactSolutionSize()) more_terms++;
            else if (f.solutionLiterals() > f.exactSolutionLiterals()) more_literals++;
            if (f.exactSearchIncomplete()) not_proven++;

            if (!sameFunction(f.getExpression(), table, n)) wrong++;
            for (int i = 0; i < f.exactSolutionsCount(); i++)
                if (!sameFunction(f.getExactExpression(i), table, n)) wrong++;
        }
        cout << n << "  " << more_terms << "  " << more_literals << "  " << wrong << "  " << not_proven << endl;
    }
}

// the middle of 5 numbers
double median(vec<double> list) {
    for (size_t i = 1; i < list.size(); i++)
        for (size_t j = i; j > 0 && list[j] < list[j - 1]; j--) {
            double temp = list[j];
            list[j] = list[j - 1];
            list[j - 1] = temp;
        }
    return list[list.size() / 2];
}

void growth() {
    cout << "\nGrowth of QM, the median of 5 random functions for every n\n";
    cout << "n  rows  prime implicants  time of the prime implicants (ms)\n";
    for (int n = 4; n <= 13; n++) {
        vec<double> primes, times;
        for (int k = 0; k < 5; k++) {
            Bitset table = randomTable(n);
            Bitset dont_cares(1 << n);
            BFM f;
            f.loadTruthTable(table, dont_cares, namesOf(n));
            auto start = chrono::steady_clock::now();
            f.generatePrimeImplicants();
            auto end = chrono::steady_clock::now();
            primes.push_back(f.primeImplicantsCount());
            times.push_back(chrono::duration<double, milli>(end - start).count());
        }
        cout << n << "  " << (1 << n) << "  " << median(primes) << "  " << median(times) << endl;
    }
}

int main() {
    greedyAgainstExact();
    growth();
    return 0;
}
