#ifndef BDD_ORDER_H
#define BDD_ORDER_H

#include <ostream>
#include "Expression.h"

constexpr int MAX_BDD_VARIABLES = 30;
constexpr int MAX_PAIRS = MAX_BDD_VARIABLES / 2;

// Parse an expression using an optional variable order
void parseBDDExpression(const std::string &text,
                        VarTable &vars,
                        Expression &expression,
                        const char *order = nullptr);

// Compare interleaved and grouped variable orders
void runOrderExperiment(int maxPairs, std::ostream &out);

#endif