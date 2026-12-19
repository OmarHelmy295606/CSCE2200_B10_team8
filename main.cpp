#include <iostream>
#include <fstream>
#include <string>
#include <stdexcept>
#include "include/Expression.h"
#include "include/BooleanFunctionMinimizer.h"
#include "include/BDDEngine.h"
#include "include/BDDOrder.h"
#include <charconv>

const int MAX_Variables = 20;

void printUsage()
{
    std::cout << "Usage:\n";
    std::cout << "  bfm table \"<expression>\"                      print the truth table\n";
    std::cout << "  bfm minimize \"<expression>\"                   minimize with Quine-McCluskey\n";
    std::cout << "  bfm minimize \"<expression>\" -d \"<dont cares>\" the rows where the second expression is 1 are dont cares\n";
    std::cout << "  bfm minimize -f <input-file>                  minimize a file of minterms (m), maxterms (M), dont cares (d)\n";
    std::cout << "      add -exact at the end of a minimize command to also find the exact minimum covers (Petrick's method)\n";
    std::cout << "  bfm count \"<expression>\"                      count satisfying assignments\n";

    std::cout << "  bfm bdd \"<expression>\" [-order A,B,C] [-sift] [-dot <file>]  show BDD statistics\n";
    std::cout << "      list every variable exactly once in -order, from top to bottom\n";

    std::cout << "  bfm equiv \"<expression1>\" \"<expression2>\"    check if two expressions are the same function\n";

    std::cout << "  bfm order-exp <n>    compare interleaved and grouped orders for 1 to n pairs (max "
              << MAX_PAIRS << ")\n";

    std::cout << "\nExpression: variables are a letter with optional digits (A, x1).\n";
    std::cout << "  NOT: !A or A'    AND: AB or A*B    XOR: A^B    OR: A+B\n";
}

bool loadExpression(const std::string &text, VarTable &vars, Expression &expression, int max_variables = MAX_Variables)
{
    if (!expression.parse(text, vars))
    {
        std::cerr << "ERROR: " << expression.error() << std::endl;
        return false;
    }
    if (vars.size() > max_variables)
    {
        std::cerr << "ERROR: number of variables must be at most " << max_variables << std::endl;
        return false;
    }
    return true;
}

void minimizeAndPrint(BFM &function, bool exact)
{
    function.generatePrimeImplicants();
    function.generateEPIs();
    function.printInput();
    function.greedyCover();
    if (exact)
    {
        function.row_col_dominance();
        function.Petriks_Method();
    }
    function.generateExpressions();
    function.printExpression();
    if (exact)
        function.printExactSolutions();
}

// checks a minimized expression against the input with BDDs:
// they must be the same function on every row that is not a dont care
bool sameOutsideDontCares(BDDEngine &engine, int input, int dont_cares, const std::string &result, VarTable &vars)
{
    Expression minimized;
    if (!minimized.parse(result, vars))
        return false;
    int g = engine.fromExpression(minimized);

    // input XOR result is 1 exactly where they differ; AND NOT dont cares keeps only the rows that matter
    int difference = engine.bddAnd(engine.bddXor(input, g), engine.bddNot(dont_cares));
    return difference == 0;
}

void printBDDCheck(BFM &function, const Expression &expression, const Expression &dont_care_expression,
                   bool has_dont_cares, VarTable &vars, bool exact)
{
    BDDEngine engine(vars.size());
    int input = engine.fromExpression(expression);
    int dont_cares = has_dont_cares ? engine.fromExpression(dont_care_expression) : 0;

    bool all_equivalent = sameOutsideDontCares(engine, input, dont_cares, function.getExpression(), vars);
    if (exact)
    {
        for (int i = 0; i < function.exactSolutionsCount(); i++)
        {
            if (!sameOutsideDontCares(engine, input, dont_cares, function.getExactExpression(i), vars))
                all_equivalent = false;
        }
    }

    if (all_equivalent)
        std::cout << "BDD check: the minimized expression is equivalent to the input" << std::endl;
    else
        std::cout << "BDD check: FAILED, the minimized expression is not equivalent to the input" << std::endl;
}

int runTableCommand(const std::string &text)
{
    // parse once here to check the number of variables before the 2^n rows are made
    VarTable check_vars;
    Expression check;
    if (!loadExpression(text, check_vars, check))
        return 1;

    // runTable is written by Member 3 in Expression.cpp
    VarTable vars;
    runTable(text, vars);
    return 0;
}

int runCount(const std::string &text)
{
    VarTable vars;
    Expression expression;

    if (!loadExpression(text, vars, expression, MAX_BDD_VARIABLES))
        return 1;

    BDDEngine engine(vars.size());
    int root = engine.fromExpression(expression);
    std::cout << engine.satCount(root) << " of " << (1ULL << vars.size()) << '\n';
    return 0;
}


void collectAndPrint(BDDEngine &engine)
{
    int made = engine.storage().liveNodes();
    int freed = engine.storage().collectGarbage();
    std::cout << "Garbage collection: made " << made << ", freed " << freed
              << ", " << engine.storage().liveNodes() << " left\n";
}

int runEquiv(const std::string &text1, const std::string &text2)
{
    VarTable vars;
    Expression expression1, expression2;
    if (!loadExpression(text1, vars, expression1, MAX_BDD_VARIABLES))
        return 1;
    if (!loadExpression(text2, vars, expression2, MAX_BDD_VARIABLES))
        return 1;

    BDDEngine engine(vars.size());
    int f = engine.fromExpression(expression1);
    engine.storage().ref(f);
    int g = engine.fromExpression(expression2);
    engine.storage().ref(g);

    if (engine.equivalent(f, g))
    {
        std::cout << "EQUIVALENT\n";
    }
    else
    {
        std::cout << "NOT EQUIVALENT\n";

        // f XOR g is 1 exactly on the inputs where they differ
        vec<int> input;
        engine.findOne(engine.bddXor(f, g), input);

        int row = 0;
        std::cout << "They differ at:";
        for (int i = 0; i < vars.size(); i++)
        {
            std::cout << " " << vars.name(i) << "=" << input[i];
            row = (row << 1) | input[i];
        }
        if (vars.size() == 0)
            std::cout << " every input";
        std::cout << " (first = " << engine.storage().evaluate(f, row)
                  << ", second = " << engine.storage().evaluate(g, row) << ")\n";
    }

    collectAndPrint(engine);
    return 0;
}

void printVarOrder(const BDDStorage &store, const VarTable &vars)
{
    for (int l = 0; l < store.numVars(); l++)
    {
        if (l > 0)
            std::cout << ",";
        std::cout << vars.name(store.varAtLevel(l));
    }
}

int runBDD(int argc, char *argv[])
{
    const char *order = nullptr;
    const char *dotFile = nullptr;
    bool doSift = false;

    for (int i = 3; i < argc; i++)
    {
        std::string option = argv[i];

        if (option == "-sift")
        {
            if (doSift)
                throw std::invalid_argument(
                    "duplicate option: -sift");
            doSift = true;
            continue;
        }

        if (option != "-order" && option != "-dot")
            throw std::invalid_argument(
                "unknown bdd option: " + option);

        if (i + 1 >= argc || !argv[i + 1][0] ||
            std::string(argv[i + 1]) == "-dot" ||
            std::string(argv[i + 1]) == "-order" ||
            std::string(argv[i + 1]) == "-sift")
            throw std::invalid_argument(
                "missing value for " + option);

        if ((option == "-order" && order) ||
            (option == "-dot" && dotFile))
            throw std::invalid_argument(
                "duplicate option: " + option);

        if (option == "-order")
            order = argv[i + 1];
        else
            dotFile = argv[i + 1];
        i++;
    }

    VarTable vars;
    Expression expression;

    parseBDDExpression(argv[2], vars, expression, order);

    BDDEngine engine(vars.size());
    int root = engine.fromExpression(expression);
    engine.storage().ref(root);

    std::cout << "Reachable nodes: " << engine.storage().countReachable(root) << '\n';
    std::cout << "Stored nodes: " << engine.storage().size() << '\n';
    std::cout << "Cache hits: " << engine.cacheHits()
              << ", misses: " << engine.cacheMisses() << '\n';
    collectAndPrint(engine);

    if (doSift)
    {
        int beforeNodes = engine.storage().liveNodes();
        std::cout << "Before sift: " << beforeNodes << " nodes, order: ";
        printVarOrder(engine.storage(), vars);
        std::cout << '\n';

        int afterNodes = engine.sift();
        std::cout << "After sift: " << afterNodes << " nodes, order: ";
        printVarOrder(engine.storage(), vars);
        std::cout << '\n';
    }

    if (dotFile == nullptr)
        return 0;

    std::ofstream out(dotFile);
    if (!out)
    {
        std::cerr << "ERROR: could not open " << dotFile << '\n';
        return 1;
    }

    engine.writeDot(root, vars, out);

    out.close();
    if (!out)
    {
        std::cerr << "ERROR: could not finish writing " << dotFile << '\n';
        return 1;
    }
    return 0;
}

int runMinimize(const std::string &text, const std::string &dont_cares, bool exact)
{
    // the two expressions share the variable table, so a name means the same variable in both
    VarTable vars;
    Expression expression, dont_care_expression;
    if (!loadExpression(text, vars, expression))
        return 1;
    if (!dont_cares.empty() && !loadExpression(dont_cares, vars, dont_care_expression))
        return 1;

    int n = vars.size();
    Bitset table = expression.truthTable(n);
    Bitset dont_care_rows(table.size());
    if (!dont_cares.empty())
        dont_care_rows = dont_care_expression.truthTable(n);

    // the minimizer takes the names as a list, so it does not depend on the parser
    vec<std::string> names;
    for (int i = 0; i < n; i++)
        names.push_back(vars.name(i));

    BFM function;
    function.loadTruthTable(table, dont_care_rows, names);
    minimizeAndPrint(function, exact);

    // the two halves of the project check each other
    printBDDCheck(function, expression, dont_care_expression, !dont_cares.empty(), vars, exact);
    return 0;
}

int runMinimizeFile(const std::string &inputfile, bool exact)
{
    BFM function;
    if (!function.loadBF(inputfile))
    {
        return 1; // the error is printed already
    }
    minimizeAndPrint(function, exact);
    return 0;
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        printUsage();
        return 1;
    }
    std::string command = argv[1];

    // -exact can be added at the end of any minimize command
    bool exact = false;
    if (command == "minimize" && argc > 3 && std::string(argv[argc - 1]) == "-exact")
    {
        exact = true;
        argc--;
    }

    try
    {
        if (command == "table" && argc == 3)
            return runTableCommand(argv[2]);

        if (command == "count" && argc == 3)
            return runCount(argv[2]);

        if (command == "bdd" && argc >= 3)
            return runBDD(argc, argv);

        if (command == "equiv" && argc == 4)
            return runEquiv(argv[2], argv[3]);

        if (command == "order-exp" && argc == 3)
        {
            std::string arg = argv[2];

            int maxPairs = 0;

            const char *end = arg.data() + arg.size();

            auto result = std::from_chars(
                arg.data(), end, maxPairs);

            if (result.ec != std::errc() || result.ptr != end)
                throw std::invalid_argument(
                    "order-exp expects a whole number of pairs");

            runOrderExperiment(maxPairs, std::cout);

            return 0;
        }

        if (command == "minimize" && argc == 4 && std::string(argv[2]) == "-f")
            return runMinimizeFile(argv[3], exact);

        if (command == "minimize" && argc == 3)
            return runMinimize(argv[2], "", exact);

        if (command == "minimize" && argc == 5 && std::string(argv[3]) == "-d")
            return runMinimize(argv[2], argv[4], exact);
    }
    catch (const std::exception &e)
    {
        std::cerr << "ERROR: " << e.what() << std::endl;
        return 1;
    }
    printUsage();
    return 1;
}