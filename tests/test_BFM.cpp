#include <iostream>
#include <fstream>
#include <string>
#include "../include/BooleanFunctionMinimizer.h"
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

// loads a file and runs the whole minimization, returns false if the file is rejected
bool minimizeFile(BFM& f, const string& path) {
    if (!f.loadBF(path)) return false;
    f.generatePrimeImplicants();
    f.generateEPIs();
    f.greedyCover();
    f.generateExpressions();
    return true;
}

// builds a truth table from a list of rows, -1 ends the list
Bitset tableOf(int rows, const int* ones) {
    Bitset table(rows);
    for (int i = 0; ones[i] != -1; i++) table.set(ones[i]);
    return table;
}

// runs the whole minimization on a truth table
void minimizeTable(BFM& f, const Bitset& table, const Bitset& dont_cares, const vec<string>& names) {
    f.loadTruthTable(table, dont_cares, names);
    f.generatePrimeImplicants();
    f.generateEPIs();
    f.greedyCover();
    f.generateExpressions();
}

// the number of product terms in the first line of an expected file (the exact minimum)
int expectedTerms(const string& path) {
    ifstream in(path);
    string line;
    getline(in, line);
    int terms = 1;
    for (size_t i = 0; i < line.size(); i++)
        if (line[i] == '+') terms++;
    return terms;
}

// runs the exact cover after the greedy one
bool minimizeFileExact(BFM& f, const string& path) {
    if (!f.loadBF(path)) return false;
    f.generatePrimeImplicants();
    f.generateEPIs();
    f.greedyCover();
    f.row_col_dominance();
    f.Petriks_Method();
    f.generateExpressions();
    return true;
}

// an expression with its spaces removed and its terms sorted, so the order of the terms does not matter
string normalized(const string& expression) {
    vec<string> terms;
    string term;
    for (size_t i = 0; i <= expression.size(); i++) {
        if (i == expression.size() || expression[i] == '+') {
            if (!term.empty()) terms.push_back(term);
            term = "";
        }
        else if (expression[i] != ' ' && expression[i] != '\r') term += expression[i];
    }
    // insertion sort of the terms
    for (size_t i = 1; i < terms.size(); i++) {
        for (size_t j = i; j > 0 && terms[j] < terms[j - 1]; j--) {
            string temp = terms[j];
            terms[j] = terms[j - 1];
            terms[j - 1] = temp;
        }
    }
    string result;
    for (size_t i = 0; i < terms.size(); i++) result += (i > 0 ? "+" : "") + terms[i];
    return result;
}

// true if the exact solutions are exactly the lines of the expected file (in any order)
bool matchesExpectedFile(BFM& f, const string& path) {
    ifstream in(path);
    string line;
    int lines = 0;
    while (getline(in, line)) {
        if (normalized(line).empty()) continue;
        lines++;
        bool found = false;
        for (int i = 0; i < f.exactSolutionsCount(); i++)
            if (normalized(f.getExactExpression(i)) == normalized(line)) found = true;
        if (!found) return false;
    }
    return lines == f.exactSolutionsCount();
}

int main(int argc, char* argv[]) {
    string cases = (argc > 1) ? argv[1] : "TestCasesQM";

    // every valid file: loaded, a correct cover, and not smaller than the exact minimum
    const char* valid[] = {
        "01_column1_only", "02_up_to_column2", "03_up_to_column3", "04_up_to_column4",
        "05_all_minterms", "06_only_PI", "07_one_and_two_ones", "08_three_and_four_ones",
        "09_maxterm_conversion", "10_row_column_dominance", "11_petrick", "12_ten_vars_long",
        "13_petrick_cyclic_two_solutions", "14_petrick_twelve_solutions"
    };
    for (int i = 0; i < 14; i++) {
        string name = valid[i];
        BFM f;
        bool loaded = minimizeFile(f, cases + "/valid/" + name + ".txt");
        check(loaded, name + ": the file is loaded");
        if (!loaded) continue;
        check(f.solutionIsCorrect(), name + ": the greedy solution covers the function");
        check(f.solutionSize() >= expectedTerms(cases + "/expected/" + name + ".txt"),
              name + ": not fewer terms than the exact minimum");
    }

    // results known by hand
    BFM column1;
    minimizeFile(column1, cases + "/valid/01_column1_only.txt");
    check(column1.getExpression() == "A'B'C'D'", "01: m0 of 4 variables is A'B'C'D'");

    BFM all;
    minimizeFile(all, cases + "/valid/05_all_minterms.txt");
    check(all.getExpression() == "1", "05: all minterms give 1");

    BFM maxterms;
    minimizeFile(maxterms, cases + "/valid/09_maxterm_conversion.txt");
    check(maxterms.solutionSize() == 2, "09: the maxterm input gives 2 terms");

    BFM cyclic;
    minimizeFile(cyclic, cases + "/valid/13_petrick_cyclic_two_solutions.txt");
    check(cyclic.primeImplicantsCount() == 6, "13: the cyclic function has 6 prime implicants");
    check(cyclic.essentialPrimeImplicantsCount() == 0, "13: none of them is essential");
    check(cyclic.solutionSize() == 3 && cyclic.solutionLiterals() == 6, "13: greedy finds 3 terms with 6 literals");

    // a function where greedy is not minimal (the exact answer has 4 terms, 9 literals)
    BFM greedy;
    check(minimizeFile(greedy, cases + "/greedy/01_greedy_not_minimal.txt"), "greedy example: the file is loaded");
    check(greedy.solutionIsCorrect(), "greedy example: the cover is still correct");
    check(greedy.solutionSize() == 5, "greedy example: greedy takes 5 terms");


    // loading from a truth table: AB + A'C + BC is 1 on the rows 1, 3, 6, 7
    vec<string> abc;
    abc.push_back("A"); abc.push_back("B"); abc.push_back("C");
    int rows[] = {1, 3, 6, 7, -1};
    BFM t;
    minimizeTable(t, tableOf(8, rows), Bitset(8), abc);
    check(t.getExpression() == "A'C + AB", "table: AB + A'C + BC gives A'C + AB");

    // a dont care that is also 1 in the table is a dont care, so 0 alone gives 0
    int zero_row[] = {0, -1};
    BFM d;
    minimizeTable(d, tableOf(8, zero_row), tableOf(8, zero_row), abc);
    check(d.getExpression() == "0", "table: the dont cares win over the table");

    // the names come from the caller
    vec<string> xy;
    xy.push_back("x1"); xy.push_back("y1");
    int x_rows[] = {2, 3, -1};
    BFM n;
    minimizeTable(n, tableOf(4, x_rows), Bitset(4), xy);
    check(n.getExpression() == "x1", "table: the names x1, y1 are printed back");

    // the same object can load a file after a table
    check(minimizeFile(n, cases + "/valid/09_maxterm_conversion.txt") && n.solutionSize() == 2,
          "table: a BFM can load a file after a table");

    // the exact cover (Petrick's method) gives exactly the expected solutions of every valid file
    for (int i = 0; i < 14; i++) {
        string name = valid[i];
        BFM f;
        check(minimizeFileExact(f, cases + "/valid/" + name + ".txt"), name + ": loaded for the exact cover");
        check(!f.exactSearchIncomplete(), name + ": the exact search finished");
        check(matchesExpectedFile(f, cases + "/expected/" + name + ".txt"), name + ": Petrick gives the expected solutions");
        check(f.exactSolutionSize() < f.solutionSize() ||
              (f.exactSolutionSize() == f.solutionSize() && f.exactSolutionLiterals() <= f.solutionLiterals()),
              name + ": the exact cover is not worse than the greedy cover");
    }

    // the cyclic function has 2 exact covers
    BFM cyclicExact;
    minimizeFileExact(cyclicExact, cases + "/valid/13_petrick_cyclic_two_solutions.txt");
    check(cyclicExact.exactSolutionsCount() == 2, "13: Petrick finds the 2 minimal covers");
    check(cyclicExact.exactSolutionSize() == 3 && cyclicExact.exactSolutionLiterals() == 6, "13: each has 3 terms and 6 literals");

    // the greedy example: the exact cover beats greedy
    BFM greedyExact;
    minimizeFileExact(greedyExact, cases + "/greedy/01_greedy_not_minimal.txt");
    check(greedyExact.solutionSize() == 5, "greedy example: greedy takes 5 terms");
    check(greedyExact.exactSolutionSize() == 4 && greedyExact.exactSolutionLiterals() == 9,
          "greedy example: the exact cover has 4 terms and 9 literals");

    // invalid files are rejected
    const char* invalid[] = {
        "01_only_dont_cares", "02_out_of_range", "03_duplicate_minterm", "04_mixed_m_and_M", "05_spaces"
    };
    cout << "(the 6 ERROR lines below are expected)" << endl;
    for (int i = 0; i < 5; i++) {
        string name = invalid[i];
        BFM f;
        check(!f.loadBF(cases + "/invalid/" + name + ".txt"), name + ": the invalid file is rejected");
    }
    BFM missing;
    check(!missing.loadBF(cases + "/no_such_file.txt"), "a missing file is rejected");

    cout << passed << " passed, " << failed << " failed" << endl;
    return 0;
}
