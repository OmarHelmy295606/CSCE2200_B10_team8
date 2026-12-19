#include "../include/BooleanFunctionMinimizer.h"

bool operator==(const ImplicantKey& a, const ImplicantKey& b){
    return a.value == b.value && a.mask == b.mask;
}

unsigned int hashOf(const ImplicantKey& k){
    return (unsigned int)k.value * 1000003u + (unsigned int)k.mask;
}

BFM::BFM() : minterms_set(1), dont_cares_set(1), is_essential(1) {}

void BFM::resetData(){
    int rows = 1 << variables_num;
    input_terms.clear();
    minterms.clear();
    dont_cares.clear();
    minterms_set = Bitset(rows);
    dont_cares_set = Bitset(rows);
    prime_implicants.clear();
    Essential_prime_implicants.clear();
    Greedy_prime_implicants.clear();
    solution.clear();
    expression.clear();
    remaining_minterms.clear();
    Secondary_EPIs.clear();
    Petrick_PIs.clear();
    Petriks_solutions.clear();
    solutions.clear();
    exact_expressions.clear();
    search_incomplete = false;
}

bool BFM::validInput(std::string inputfile){
    std::ifstream input(inputfile);

    //check if input is opened
    if (!input) {
        error_message = "ERROR: could not open the file!" ;
        return false;
    }

    //read file word by word
    std::string line1, line2, line3; //if there are extra lines we will ignore them.


    //checking if there are any empty lines.
    if(!std::getline(input, line1) || !std::getline(input, line2)){
        error_message = "ERROR: Missing lines from input file!";
        return false;
    }
    std::getline(input, line3); // No third line means there are no DCs.

    input.close();

    removeExtraWindowsFileLetters(line1);
    removeExtraWindowsFileLetters(line2);
    removeExtraWindowsFileLetters(line3);


    if(line1.empty() || line2.empty()){
        error_message = "ERROR: Missing lines from input file!";
        return false;
    }

    //check line 1 (number of variables)

    if(!readNumberofVariables(line1)){
        return false;
    }
    resetData();
    int number_of_rows = 1 << variables_num;

    Bitset is_row_used(number_of_rows);

    if(line2[0] == 'm'){
        is_using_minterms = true;
        if(!readTerms(line2, 'm', is_row_used, input_terms)) return false;
    }

    else if(line2[0] == 'M'){
        is_using_minterms = false;
        if(!readTerms(line2, 'M', is_row_used, input_terms)) return false;
    }
    else{
        error_message = "ERROR: line 2 must start with 'm' (minterms) or 'M' (maxterms)";
        return false;
    }

    if(!readTerms(line3, 'd', is_row_used, dont_cares)) return false;
    for(size_t i=0;i<dont_cares.size();i++) dont_cares_set.set(dont_cares[i]);

    if(is_using_minterms){
        minterms = input_terms;
        for(size_t i=0;i<minterms.size();i++) minterms_set.set(minterms[i]);
    }
    else{
        convertMaxtermsToMinterms(is_row_used);
    }

    if(minterms.empty()){
        error_message = "ERROR: the function has no minterms";
        return false;
    }

    // the variables of a file are named A, B, C, ...
    variable_names.clear();
    for(int i=0;i<variables_num;i++){
        variable_names.push_back(std::string(1, char('A' + i)));
    }

    return true;
}

void BFM::removeExtraWindowsFileLetters(std::string& line){
    if(!line.empty() && line.back() == '\r')
        line.pop_back();
}

bool BFM::readNumberofVariables(std::string line){
    int n = 0;
    size_t line_size = line.size();
    for(size_t i = 0; i < line_size; i++){
        if (line[i] < '0' || line[i] > '9') {
             error_message = "ERROR: invalid number of variables";
             return false;
        }
        n = n * 10 + (line[i] - '0');
        if (n > 20) {
            error_message = "ERROR: number of variables must be between 1 and 20";
            return false;
        }
    }
    if(n < 1 || n > 20){
        error_message = "ERROR: number of variables must be between 1 and 20";
        return false;
    }

    variables_num = n;
    return true;
}

bool BFM::readTerms(std::string line, char letter, Bitset& is_row_used, vec<int>& terms){
    int max_number_of_rows = is_row_used.size() - 1;
    size_t line_size = line.size();
    std::string term_name;
    if(letter == 'm')   term_name = "minterm";
    else if(letter == 'M') term_name = "maxterm";
    else term_name = "dont care";

    size_t j =0;
    for(size_t i=0; i <line_size; i=j){
        if(line[i] != letter){
            if((letter == 'm' && line[i] == 'M') || (letter == 'M' && line[i] == 'm')){
                error_message = "ERROR: cannot mix minterms (m) and maxterms (M)";
            }
            else{
                error_message = "ERROR: invalid " + term_name + " (expected '" + letter + "')";
            }
            return false;
        }
        j = i+1;
        int n=0;
        while(j < line_size && line[j] >= '0' && line[j] <= '9'){
            n = n * 10 + (line[j] - '0');
            j++;
            if(n > max_number_of_rows) break; // preventing overflow
        }
        if(j == i + 1){
            error_message = "ERROR: missing number after '" + std::string(1, letter) + "'";
            return false;
        }
        // check if out of bounds
        if (n > max_number_of_rows) {
            error_message = "ERROR: invalid " + term_name + " (out of range)";
            return false;
        }

        //check if used before (on this line, or on line 2 for dont cares)
        if(is_row_used.test(n)){
            error_message = "ERROR: " + term_name + " " + std::to_string(n) + " used before";
            return false;
        }

        //update used rows and save the term
        is_row_used.set(n);
        terms.push_back(n);

        //check if there are still terms (i.e. if a comma is expected)
        if(j < line_size){

            //check if it is comma
            if(line[j] != ','){
                error_message = "ERROR: expected ',' between " + term_name + "s";
                return false;
            }

            //go to the next index
            j++;

            if(j == line_size){
                error_message = "ERROR: line ends with a comma";
                return false;
            }
        }
    }
    return true;
}

void BFM::convertMaxtermsToMinterms(Bitset& is_row_used){
    int number_of_rows = is_row_used.size();
    for(int row=0;row<number_of_rows;row++){
        if(!is_row_used.test(row)){
            minterms.push_back(row);
            minterms_set.set(row);
        }
    }
}

bool BFM::loadBF(std::string inputfile){
    if(!validInput(inputfile)){
        std::cerr << error_message << std::endl;
        return false;
    }

    return true;
}

void BFM::loadTruthTable(const Bitset& table, const Bitset& dont_care_rows, const vec<std::string>& names){
    variables_num = (int)names.size();
    resetData(); // needs variables_num to make the Bitsets the right size
    is_using_minterms = true;

    variable_names.clear();
    for(size_t i=0;i<names.size();i++) variable_names.push_back(names[i]);

    for(int row=0;row<table.size();row++){
        if(dont_care_rows.test(row)){
            dont_cares.push_back(row);
            dont_cares_set.set(row);
        }
        else if(table.test(row)){
            minterms.push_back(row);
            minterms_set.set(row);
        }
    }
    input_terms = minterms;
}

void BFM::printTermList(const std::string label, const vec<int>& terms) {
    std::cout << label << ": ";

    if (terms.empty()) {
        std::cout << "none\n";
        return;
    }

    for (size_t i = 0; i < terms.size(); ++i) {
        if (i > 0) {
            std::cout << " ";
        }
        std::cout << terms[i];
    }
    std::cout << "\n";
}

//print prime implicants & essential prime implicants
void BFM::ePI_printer(std::string type, const vec<implicant>& terms) {
    std::cout << type<< ": \n";
    if(terms.empty()) std::cout << "none\n";

    // the width of a literal's column, so the names with digits (x1) stay aligned
    size_t cell_width = 3;
    for(int v=0;v<variables_num;v++){
        if(variable_names[v].size() + 2 > cell_width) cell_width = variable_names[v].size() + 2;
    }

    size_t size = terms.size();
    for(size_t i = 0; i < size; i++) {
        std::cout << '\n' << i+1 << " ";
        //loop over the variables of the prime implicant

        for(int v=0;v<variables_num;v++){
            int bit = variables_num - 1 - v;
            if((terms[i].mask >> bit) & 1) std::cout<<'-';
            else if((terms[i].value >> bit) & 1) std::cout<<'1';
            else std::cout<<'0';
        }
        std::cout << "   ";

        for(int v=0;v<variables_num;v++){
            int bit = variables_num - 1 - v;
            std::string cell = "-";

            if(!((terms[i].mask >> bit) & 1)){
                cell = variable_names[v];
                if(!((terms[i].value >> bit) & 1)) cell += "'";
            }
            std::cout << std::left << std::setw(cell_width) << cell;
        }
        std::cout << "      ";

        //print min & dont care terms
        std::cout << "minterms covered: ";
        for(size_t c=0;c<terms[i].covered.size();c++){
            std::cout << terms[i].covered[c] << " ";
        }
        std::cout << "\n" << std::setw(std::to_string(i+1).size() + 1 + variables_num + 3 + cell_width*variables_num + 6) << "" << "don't cares covered: ";
        // the dont cares are not stored in covered, so we go over the rows of the implicant again
        int sub = 0;
        while(true){
            if(dont_cares_set.test(terms[i].value | sub)) std::cout << (terms[i].value | sub) << " ";
            if(sub == terms[i].mask) break;
            sub = (sub - terms[i].mask) & terms[i].mask;
        }
        std::cout << std::endl;
    }
    std::cout << std::endl;
}

void BFM::printInput() {
    //print number of variables
    std::cout << "Number of Variables: " << variables_num << std::endl;
    if(!is_using_minterms){
        std::cout << "(the input was maxterms, converted to minterms)" << std::endl;
    }

    printTermList("minterms", minterms);
    printTermList("dontcares", dont_cares);

    std::cout << std::endl;

    //print prime implicants
    ePI_printer("Prime Implicants", prime_implicants);
    ePI_printer("Essential Prime Implicants", Essential_prime_implicants);
}

std::string BFM::decimalToBinary(int num, int n) {
    std::string bits = "";

    while (num > 0) {
        bits = char('0' + (num % 2)) + bits;
        num /= 2;
    }

    while ((int)bits.length() < n) {
        bits = "0" + bits;
    }

    return bits;
}

int BFM::CountOnes(int bin_term) {//binary input expected
    int ones=0;
    while(bin_term){
        bin_term = bin_term & (bin_term -1);
        ones++;
    }
    return ones;
}

BFM::implicant BFM::makeImplicant(int value, int mask){
    implicant x;
    x.value = value;
    x.mask = mask;
    x.used = false;
    return x;
}

// adds the implicant to the bucket of its number of ones, and makes the bucket if it is the first one
void BFM::addToGroup(hashMap<int, vec<implicant> >& groups, int ones, const implicant& x){
    vec<implicant>* group = groups.find(ones);
    if(group == nullptr){
        groups.insert(ones, vec<implicant>());
        group = groups.find(ones);
    }
    group->push_back(x);
}

// An implicant covers the rows we get by putting every 0/1 combination in its dashes.
// Going over the subsets of the mask in increasing order gives the rows in order.
void BFM::fillCovered(implicant& x){
    x.covered.clear();
    int sub = 0;
    while(true){
        if(isMinterm(x.value | sub)) x.covered.push_back(x.value | sub);
        if(sub == x.mask) break;
        sub = (sub - x.mask) & x.mask; // the next subset of the mask
    }
}

void BFM::generatePrimeImplicants(){
    prime_implicants.clear();
    // The hash map buckets group the terms by their number of ones (key: number of ones, value: the terms that have it)
    hashMap<int, vec<implicant> >* current = new hashMap<int, vec<implicant> >();
    for(size_t i=0;i<minterms.size();i++){
        int m = minterms[i];
        addToGroup(*current, CountOnes(m), makeImplicant(m, 0));
    }
    for(size_t i=0;i<dont_cares.size();i++){
        int d = dont_cares[i];
        addToGroup(*current, CountOnes(d), makeImplicant(d, 0));
    }

    hashMap<ImplicantKey, bool> implacants_added;
    bool something_to_merge = true;
    while(something_to_merge){
        something_to_merge = false; // if there is something to merge, the boolean will change the value inside the loop conditions
        hashMap<int, vec<implicant> >* next = new hashMap<int, vec<implicant> >();
        for(int k=0;k< variables_num; k++){
            vec<implicant>* group_a = current->find(k);
            vec<implicant>* group_b = current->find(k+1);
            //if this bucket or the next one is empty, go to the next one
            if(group_a == nullptr || group_b == nullptr) continue;
            for(size_t i=0;i<group_a->size();i++){
                implicant& a = (*group_a)[i];
                for(size_t j=0;j<group_b->size();j++){
                    implicant& b = (*group_b)[j];
                    if(a.mask != b.mask)   continue; // they need to have the same mask
                    int difference = a.value ^ b.value; // ^ is the XOR operator
                    if(difference ==0 || (difference & (difference - 1)) != 0){
                        continue;
                    } // they need to differ in exactly 1 bit
                    // if the two implicants passed this level, then they will be merged
                    a.used = true;
                    b.used = true;
                    something_to_merge = true;

                    //if the pair does not exist, add it to the 'next' buckets
                    ImplicantKey key = {a.value & b.value, a.mask | difference};
                    if(implacants_added.contains(key)) continue;
                    implacants_added.insert(key, true);

                    // the merged implicant lost a one from b, so it has k ones like a
                    addToGroup(*next, k, makeImplicant(key.value, key.mask));
                }
            }
        }

        // anything not covered in this round is a Prime Implicant
        for(int i=0;i<=variables_num;i++){
            vec<implicant>* group = current->find(i);
            if(group == nullptr) continue;
            for(size_t j=0;j<group->size();j++){
                implicant& x = (*group)[j];
                if(!x.used) {
                    //check if it covers any minterms, if not ignore it
                    fillCovered(x);
                    if(!x.covered.empty()) prime_implicants.push_back(x);
                }
            }
        }
        delete current;
        current = next;
    }
    delete current;
}


bool BFM::isMinterm(int k){
    return minterms_set.test(k);
}


void BFM::generateEPIs(){
    Essential_prime_implicants.clear();
    is_essential = Bitset((int)prime_implicants.size());

    // for every row: how many PIs cover it, and one of them (if there is only one, it is the essential one)
    int rows = 1 << variables_num;
    vec<int> cover_count(rows, 0);
    vec<int> last_PI(rows, -1);
    for(size_t i=0;i<prime_implicants.size();i++){
        const implicant& x = prime_implicants[i];
        for(size_t c=0;c<x.covered.size();c++){
            cover_count[x.covered[c]]++;
            last_PI[x.covered[c]] = (int)i;
        }
    }
    // check for the indices
    for(size_t i=0;i<minterms.size();i++){
        int m = minterms[i];
        if(cover_count[m] == 1){
            if(!is_essential.test(last_PI[m])){
                Essential_prime_implicants.push_back(prime_implicants[last_PI[m]]);
                is_essential.set(last_PI[m]);
            }
        }
    }
}

vec<int> BFM::getUncoveredMinterms(){
    // mark every minterm that an EPI covers
    Bitset covered_rows(1 << variables_num);
    for(size_t i=0;i<Essential_prime_implicants.size();i++){
        const implicant& epi = Essential_prime_implicants[i];
        for(size_t c=0;c<epi.covered.size();c++) covered_rows.set(epi.covered[c]);
    }

    vec<int> notCoveredMinterms;
    for(size_t i=0;i<minterms.size();i++){
        if(!covered_rows.test(minterms[i])) notCoveredMinterms.push_back(minterms[i]);
    }
    return notCoveredMinterms;
}
void BFM::printUncoveredMinterms(){
    printTermList("Minterms not covered by EPIs", getUncoveredMinterms());
}

//after getting the essential prime implicants, we need to choose which prime implicants to include for the final expression.

// the heap gives the candidate that covers the most uncovered minterms, and on a tie the one with the fewest literals
bool BFM::coverCandidate::operator>(const coverCandidate& other) const{
    if(gain != other.gain) return gain > other.gain;
    if(literals != other.literals) return literals < other.literals;
    return index < other.index;
}

int BFM::countUncovered(const implicant& x, const Bitset& uncovered){
    int count = 0;
    for(size_t c=0;c<x.covered.size();c++){
        if(uncovered.test(x.covered[c])) count++;
    }
    return count;
}

void BFM::greedyCover(){
    /*
    The greedy choice: always take the PI that covers the most minterms that are still uncovered.
    All the non essential PIs wait in a max heap ordered by that number (the gain).
    The gain stored in the heap gets old when other PIs are chosen, but it can only go down.
    So when we pop a PI we count its gain again:
        - same as stored  -> no PI in the heap can beat it, so we choose it
        - smaller         -> we push it back with the new gain and pop again
    This way we do not rebuild the heap after every choice.
    */
    Greedy_prime_implicants.clear();

    Bitset uncovered(1 << variables_num);
    vec<int> remaining_minterms = getUncoveredMinterms();
    for(size_t i=0;i<remaining_minterms.size();i++) uncovered.set(remaining_minterms[i]);

    heap<coverCandidate> candidates;
    for(size_t i=0;i<prime_implicants.size();i++){
        if(is_essential.test((int)i)) continue;
        int gain = countUncovered(prime_implicants[i], uncovered);
        if(gain == 0) continue; // everything it covers is already covered by the EPIs
        coverCandidate candidate = {gain, literalsOf(prime_implicants[i]), (int)i};
        candidates.push(candidate);
    }

    while(uncovered.any() && !candidates.empty()){
        coverCandidate best = candidates.pop();
        const implicant& x = prime_implicants[best.index];

        int gain = countUncovered(x, uncovered);
        if(gain == 0) continue;
        if(gain < best.gain){
            best.gain = gain;
            candidates.push(best);
            continue;
        }

        Greedy_prime_implicants.push_back(x);
        for(size_t c=0;c<x.covered.size();c++) uncovered.reset(x.covered[c]);
    }

    solution = Essential_prime_implicants;
    for(size_t i=0;i<Greedy_prime_implicants.size();i++) solution.push_back(Greedy_prime_implicants[i]);
}

int BFM::literalsOf(const implicant& x){
    return variables_num - CountOnes(x.mask);
}

// the product term of an implicant, 10-1 is AB'D
std::string BFM::termOf(const implicant& x){
    std::string term;
    for(int v=0;v<variables_num;v++){
        int bit = variables_num - 1 - v;
        if((x.mask >> bit) & 1)
            continue;

        term += variable_names[v];

        if(!((x.value >> bit) & 1))
            term += "'";
    }
    if(term.empty())
        term = "1";
    return term;
}

std::string BFM::expressionOf(const vec<implicant>& terms){
    std::string current_expression;

    // Generate the SOP expression
    for(size_t j = 0; j < terms.size(); j++){

        if(j > 0)
            current_expression += " + ";

        current_expression += termOf(terms[j]);
    }

    // No terms
    if(current_expression.empty())
        current_expression = "0";
    return current_expression;
}

void BFM::generateExpressions(){
    // Clear previous expressions
    expression.clear();
    exact_expressions.clear();

    // the expression of the greedy cover
    expression = expressionOf(solution);

    // an expression for every exact minimal solution (empty if Petrick was not called)
    for(size_t i = 0; i < solutions.size(); i++){
        exact_expressions.push_back(expressionOf(solutions[i]));
    }
}

void BFM::printExpression(){
    printUncoveredMinterms();
    ePI_printer("\nPrime Implicants chosen by the greedy cover", Greedy_prime_implicants);
    std::cout << "Minimized expression: " << expression << std::endl;
    std::cout << "(" << solutionSize() << " terms, " << solutionLiterals() << " literals)" << std::endl;
}

bool BFM::solutionIsCorrect(){
    Bitset covered_rows(1 << variables_num);
    for(size_t i=0;i<solution.size();i++){
        int sub = 0;
        while(true){
            int row = solution[i].value | sub;
            // an implicant can only have minterms and dont cares inside it
            if(!isMinterm(row) && !dont_cares_set.test(row)) return false;
            covered_rows.set(row);
            if(sub == solution[i].mask) break;
            sub = (sub - solution[i].mask) & solution[i].mask;
        }
    }
    return minterms_set.isSubsetOf(covered_rows);
}

int BFM::primeImplicantsCount(){
    return (int)prime_implicants.size();
}

int BFM::essentialPrimeImplicantsCount(){
    return (int)Essential_prime_implicants.size();
}

int BFM::solutionSize(){
    return (int)solution.size();
}

int BFM::solutionLiterals(){
    int literals = 0;
    for(size_t i=0;i<solution.size();i++) literals += literalsOf(solution[i]);
    return literals;
}

std::string BFM::getExpression(){
    return expression;
}

// ------------------------------------------------------------------
// The exact minimum cover: row and column dominance, then Petrick's method
// ------------------------------------------------------------------

// an implicant covers a row if the row has the same bits as it outside the dashes
bool BFM::covers(const implicant& x, int row){
    return (row & ~x.mask) == x.value;
}

// both lists are in increasing order, so one pass over them is enough
bool BFM::isSubset(const vec<int>& small, const vec<int>& big){
    size_t j = 0;
    for(size_t i=0;i<small.size();i++){
        while(j < big.size() && big[j] < small[i]) j++;
        if(j == big.size() || big[j] != small[i]) return false;
        j++;
    }
    return true;
}

// heap sort: the max heap gives the biggest first, so we fill the list from its end
void BFM::sortAscending(vec<int>& list){
    heap<int> sorter;
    for(size_t i=0;i<list.size();i++) sorter.push(list[i]);
    for(size_t i=list.size();i>0;i--) list[i-1] = sorter.pop();
}

void BFM::row_col_dominance() {
    remaining_minterms = getUncoveredMinterms();
    int rows = 1 << variables_num;
    // Initialise remaining minterms set, a 0 bit means cancelled out
    Bitset minterm_active(rows);
    for(size_t i=0;i<remaining_minterms.size();i++){
        minterm_active.set(remaining_minterms[i]);
    }


    // Initialise PI set. a 0 bit means cancelled out. initially only for EPIs
    Bitset pi_active((int)prime_implicants.size());
    pi_active.setAll();
    pi_active.andNotWith(is_essential);

    Secondary_EPIs.clear();

    hashMap<int, vec<int> > PIs_of;
    vec<vec<int> > minterms_of(prime_implicants.size());

    bool changes_made = true;
    while (changes_made) {
        changes_made = false;

        // Secondary EPIs check: a minterm is covered by exactly one PI
        buildCoverLists(minterm_active, pi_active, PIs_of, minterms_of);

        for(size_t r=0;r<remaining_minterms.size();r++){
            int m = remaining_minterms[r];

            if (!minterm_active.test(m)) continue;

            int cover_count = 0;
            int last_seen_pi_index =-1;

            vec<int>* PIs_m = PIs_of.find(m);
            if(PIs_m == nullptr) continue;
            for(size_t k=0;k<PIs_m->size();k++){
                int i = (*PIs_m)[k];
                if (!pi_active.test(i)) continue;
                cover_count++;
                last_seen_pi_index = i;
                if(cover_count > 1) break;
            }

            if (cover_count == 1) {
                // Secondary EPI found!
                Secondary_EPIs.push_back(prime_implicants[last_seen_pi_index]);
                pi_active.reset(last_seen_pi_index); // Cross out the PI

                // Cross out all minterms this new essential PI covers
                const vec<int>& covered = prime_implicants[last_seen_pi_index].covered;
                for(size_t c=0;c<covered.size();c++){
                    minterm_active.reset(covered[c]);
                }
                changes_made = true;
            }
        }

        /* Row dominance. PI j is removed if there is a strictly cheaper PI i that covers all its minterms
        Instead of comparing every PI with every other PI, which takes minutes(sometimes hours),
        we compare those who also covers j's minterms, (in this implementation we used first minterm j covers).
        This reduces the number of comparisons by thousands on big inputs
        */

        buildCoverLists(minterm_active, pi_active, PIs_of, minterms_of);
        for(int j=0;j < (int)prime_implicants.size(); ++j) {
            if (!pi_active.test(j) || minterms_of[j].empty()) continue;
            vec<int>* sharing = PIs_of.find(minterms_of[j][0]);
            for(size_t k=0;k<sharing->size();k++){
                int i = (*sharing)[k];
                if (i == j || !pi_active.test(i)) continue;
                bool i_dominates_j = true;
                for(size_t c=0;c<minterms_of[j].size();c++){
                    if (!covers(prime_implicants[i], minterms_of[j][c])) {
                        i_dominates_j = false; // if there is a minterm in j that is not in i, i doesn't dominate j
                        break;
                    }
                }
                if(i_dominates_j){
                    // We need to check the cost (number of literals), removing a a dominated row with less literals may result in the deletion of a minimal solution
                    // Additionally, the removal of a row with equal number of literals, may result in the removal of a minimally equal solution. (We need all minimal solutions)
                    int cost_i = literalsOf(prime_implicants[i]);
                    int cost_j = literalsOf(prime_implicants[j]);
                    if (cost_i < cost_j) {
                        pi_active.reset(j); // Cross out dominated PI
                        changes_made = true;
                        break;
                    }
                }
            }
        }

        /*column dominance - if minterm x is covered by all PIs that minterm y is covered by and more, delete x.
        Instead of looping over all the minterms and compare with all the other minterms,
        we loop over the minterms and compare them with the minterms that already are covered their first PI
        */
        buildCoverLists(minterm_active, pi_active, PIs_of, minterms_of);
        for(size_t r=0;r<remaining_minterms.size();r++){
            int x = remaining_minterms[r];
            if (!minterm_active.test(x)) continue;

            vec<int>* PIs_x = PIs_of.find(x);
            if(PIs_x == nullptr) continue;
            bool x_removed = false;
            for(size_t k=0;k<PIs_x->size();k++){
                int p = (*PIs_x)[k];
                for(size_t c=0;c<minterms_of[p].size();c++){
                    int y = minterms_of[p][c];
                    if(y==x || !minterm_active.test(y))  continue;
                    vec<int>* PIs_y = PIs_of.find(y);
                    if (PIs_y == nullptr || PIs_y->empty()) continue;
                    // the lists are ordered, so one pass checks that PIs_y is a subset of PIs_x
                    if (isSubset(*PIs_y, *PIs_x)){
                        minterm_active.reset(x); // remove the dominating minterm
                        changes_made = true;
                        x_removed = true;
                        break;
                    }
                }
                if(x_removed)  break;
            }
        }
    }
    // For Petrik
    vec<int> still_active;
    for(size_t r=0;r<remaining_minterms.size();r++){
        if(minterm_active.test(remaining_minterms[r]))   still_active.push_back(remaining_minterms[r]);
    }
    remaining_minterms = still_active;
    Petrick_PIs.clear();
    for(size_t i=0;i<prime_implicants.size(); i++){
        if(pi_active.test((int)i)) Petrick_PIs.push_back(prime_implicants[i]);
    }
}
void BFM::buildCoverLists(const Bitset& minterm_active, const Bitset& PI_active, hashMap<int, vec<int> >& PIs_of, vec<vec<int> >& minterms_of){
        PIs_of.clear();
        for(int i=0;i<(int)prime_implicants.size(); ++i){
            minterms_of[i].clear();
            if (!PI_active.test(i)) continue;
            const vec<int>& covered = prime_implicants[i].covered;
            for(size_t c=0;c<covered.size();c++){
                int m = covered[c];
                if (!minterm_active.test(m)) continue;
                minterms_of[i].push_back(m);

                vec<int>* list = PIs_of.find(m);
                if(list == nullptr){
                    PIs_of.insert(m, vec<int>());
                    list = PIs_of.find(m);
                }
                list->push_back(i);
            }
        }
}


// helper for Petrik's

int BFM::countLiterals(const vec<int>& product){
    int literals = 0;
    for(size_t i=0;i<product.size();i++){
        literals += literalsOf(Petrick_PIs[product[i]]);
    }
    return literals;
}

void BFM::Petriks_Method(){
    // making the sums. example: (P1 + P2) . (P2 + P3) . (P1 + P3)
    vec<vec<int> > sums;
    for(size_t r=0;r<remaining_minterms.size();r++){
        vec<int> sum;
        for(size_t i=0;i<Petrick_PIs.size();i++){
            if(covers(Petrick_PIs[i], remaining_minterms[r])) sum.push_back((int)i);
        }
        sums.push_back(sum);
    }


    /*
        Instead of multyping the sums one at a time, we can make TWO main optimizations.
        1. Split to independent groups, so the complexity becomes the largest group's instead of the multiplication of all of them (still NP but smaller).
        The basic idea is that we may have for example:
        m0: {p0, p1}, m1: {p1, p2}, m2: {p0, p2},   m3: {p3, p4}, m4: {p4, p5}, m5: {p3, p5}
        We can see that the minimal PIs that will cover the first three minterms are independent from those which cover the last 3. The result of the two parts minimization is so independent
        Thus, we split those into groups of non-overlapping PIs, and solve each group seperately and then combine the groups' results

        2. Inside each group, we can replace the redundant multiplication with a an exact search that doesn't save products that we know is not optimal (they take tremendous time multiplying)
        The approach is a branch and bound algorithm (with some enhancments discussed in their corresponding functions).
        For the sums: {0,1} {1,2} {0,2}, we need to have a PI covering from each sum, we can branch on one of the sum, take {0, 1}
        we can choose 0, then we covered the first and thrid sums, and we still need a PI from the second, so we may take 1 or 2.
        If we took 1 instead, we exclude choosing any 0, as this will lead to redundant answers (the branch 0 is already checked), and from 1, we need to have something to cover sum 3, since 0 is excluded, we end up with 2.
        With checking non-optimal branches along the way and making some greedy choices, this reduces the time the algorithm takes by thousands of times.

        Note: The optimization ideas are originally from the book "Synthesis and optimization of digital circuits" by "De Micheli" in 1994, especially pages 47,48, 89-92, 279-281
        */
    search_incomplete = false;
    vec<vec<int> > groups = splitToGroups(sums);
    vec<vec<int> > products;
    products.push_back(vec<int>()); // one empty product to start combining with
    for(size_t g=0;g<groups.size();g++){
        vec<vec<int> > group_sums;
        for(size_t s=0;s<groups[g].size();s++) group_sums.push_back(sums[groups[g][s]]);
        vec<vec<int> > group_products = findMinimalCovers(group_sums);

        // combine every answer so far with every answer of this group
        // example: products {P1}, {P2} and group answers {P5}, {P6} -> {P1,P5}, {P1,P6}, {P2,P5}, {P2,P6}
        vec<vec<int> > combined;
        for(size_t a=0;a<products.size();a++){
            for(size_t b=0;b<group_products.size();b++){
                if((int)combined.size() >= Max_Solutions) break; // as the size of storing thousands of solutions containing hundreds of of implicants can crash the RAM, we keep only the first optimal answers
                vec<int> joined = products[a];
                for(size_t k=0;k<group_products[b].size();k++) joined.push_back(group_products[b][k]);
                sortAscending(joined);
                combined.push_back(joined);
            }
        }
        products = combined;
    }
    // finding the minimal solution: fewest PIs then fewsest Literals
    int minPIs = 2147483647;
    int minLiterals = 2147483647;
    for(size_t p=0;p<products.size();p++){
        int literals = countLiterals(products[p]);
        if((int)products[p].size() < minPIs || ((int)products[p].size() == minPIs && literals < minLiterals)){
            minPIs = (int)products[p].size();
            minLiterals = literals;
        }
    }

    // generating all the solutions that have the minimal number of PIs and literals
    solutions.clear();
    Petriks_solutions.clear();
    for(size_t p=0;p<products.size();p++){
        if((int)products[p].size() != minPIs || countLiterals(products[p]) != minLiterals)   continue;

        vec<implicant> exact_solution = Essential_prime_implicants;
        vec<implicant> Petrik_solution;
        for(size_t i=0;i<Secondary_EPIs.size();i++) exact_solution.push_back(Secondary_EPIs[i]);
        for(size_t k=0;k<products[p].size();k++){
            Petrik_solution.push_back(Petrick_PIs[products[p][k]]);
            exact_solution.push_back(Petrick_PIs[products[p][k]]);
        }
        Petriks_solutions.push_back(Petrik_solution);
        solutions.push_back(exact_solution);
    }
}


/*
Functions used inisde Petrick
A sum is a list of PI indices that cover one minterm.
A product is a list of PI indices that are chosen together (may result in an answer at the end).
*/
vec<vec<int> > BFM::splitToGroups(const vec<vec<int> >& sums){
    /*
    The function splits the sums to groups that share no PIs using Breadth-first-search (BFS). Then, each group is solved alone.
    sums: s0 = {1,2}, s1 = {2,3}, s2 = {5,6}
    groups: {s0, s1} and {s2}
    where groups store the indices of the sums.
    */
    // for every PI, store the sums that contain it
    vec<vec<int> > sums_of_PI(Petrick_PIs.size());
    for(size_t s=0;s<sums.size();s++){
        for(size_t k=0;k<sums[s].size();k++) sums_of_PI[sums[s][k]].push_back((int)s);
    }

    Bitset visited((int)sums.size());
    vec<vec<int> > groups;
    for(size_t start=0;start<sums.size();start++){
        if(visited.test((int)start)) continue;

        // BFS: start from one sum, then keep adding every sum that shares a PI with the group
        vec<int> group;
        vec<int> queue;
        queue.push_back((int)start);
        visited.set((int)start);
        for(size_t q=0;q<queue.size();q++){
            int s = queue[q];
            group.push_back(s);
            for(size_t k=0;k<sums[s].size();k++){
                const vec<int>& others = sums_of_PI[sums[s][k]];
                for(size_t o=0;o<others.size();o++){
                    if(!visited.test(others[o])){
                        visited.set(others[o]);
                        queue.push_back(others[o]);
                    }
                }
            }
        }
        groups.push_back(group);
    }
    return groups;
}


vec<vec<int> > BFM::findMinimalCovers(const vec<vec<int> >& sums){
    /*
    This function is called once to initialize the variables and vectors, and then call the recursive searchCovers.
    This function returns all the minimal solutions for one group, passed as the sums the group have
    */
    Best_PIs = 2147483647;
    Best_Literals = 2147483647;
    Best_Covers.clear();
    search_steps = 0;

    vec<int> chosen;
    vec<int> uncovered;
    for(size_t s=0;s<sums.size();s++) uncovered.push_back((int)s);
    Bitset forbidden((int)Petrick_PIs.size());

    searchCovers(sums, chosen, 0, uncovered, forbidden);
    return Best_Covers;

}

// a PI of the branching sum with the number of uncovered sums it covers. The heap gives the one that covers the most first
struct branchCandidate{
    int covers;
    int PI;
    bool operator>(const branchCandidate& other) const{
        if(covers != other.covers) return covers > other.covers;
        return PI > other.PI;
    }
};

// true if the sum (a list of PIs) has this PI
static bool sumHas(const vec<int>& sum, int PI){
    for(size_t k=0;k<sum.size();k++){
        if(sum[k] == PI) return true;
    }
    return false;
}

void BFM::searchCovers(const vec<vec<int> >& sums, vec<int>& chosen, int literals, const vec<int>& uncovered, Bitset& forbidden){
    /*
    This is the main search function. It uses the branch and bound algorithm. Since each answer needs a PI from each sum,
    we take an uncovered sum, try each of its PIs, and search the remaining sums. We cut branches when their cost will exceed the best cost we reached
    Example: sums {0,1} {1,2} {0,2}
    branch on {0, 1} -> try 0 -> covered: {0,1}, {0,2}  what is left: {1,2}. try 1 -> done. try 2 -> done.
    try choosing 1 from the first sum, forbid 0 (we already checked its branch). covered: {0,1}, {1,2}  left: {0,2}. 0 forbiden, take 2 ->done
    */

    // If the steps got drastically big, we stop and provide the current best solution. In most of the cases, it will be the best solution (but not proven). In worst cases, it can be not minimal
    search_steps++;
    if(search_steps > Max_SearchSteps){
        search_incomplete = true;
        return;
    }
    // adding PIs only make the cost bigger, so if those chosen are already bigger than the best, they will be even bigger, so we ignore what is not minimum
    int PIs = (int)chosen.size();
    if(PIs > Best_PIs || (PIs == Best_PIs && literals > Best_Literals)) return;

    // if everything is covered, this is an answer
    if(uncovered.empty()){
        if(PIs < Best_PIs || (PIs == Best_PIs && literals < Best_Literals)){
            Best_PIs = PIs;
            Best_Literals = literals;
            Best_Covers.clear();
        }
        if((int)Best_Covers.size() < Max_Solutions){
            vec<int> answer = chosen;
            sortAscending(answer);
            Best_Covers.push_back(answer);
        }
        return;
    }
    // at this point, we try to generate an answer from what we have

    // if the minimum needed PIs to cover the sums is too expensive, we cut the branch
    int needed = NeededPIs_atLeast(sums, uncovered);
    if(PIs + needed > Best_PIs) return;

    // once the answers list is full, only a strictly cheaper answer is useful.
    if((int)Best_Covers.size() >= Max_Solutions && PIs + needed == Best_PIs && literals + needed >= Best_Literals) return;

    int branch_sum = BranchSum_withLeastPIs(sums, uncovered, forbidden);
    if(branch_sum == -1) return;

    // we start by trying the PIs that cover most uncovered sum, most probably this will give good answers and eleminate more branches
    heap<branchCandidate> candidates; // the max heap gives the biggest first
    for(size_t k=0;k<sums[branch_sum].size();k++){
        int PI = sums[branch_sum][k];
        if(forbidden.test(PI)) continue;
        int covered_sums = 0;
        for(size_t u=0;u<uncovered.size();u++){
            if(sumHas(sums[uncovered[u]], PI)) covered_sums++;
        }
        branchCandidate candidate = {covered_sums, PI};
        candidates.push(candidate);
    }

    vec<int> tried;
    while(!candidates.empty()){
        int PI = candidates.pop().PI;
        // the sums that this PI does not cover are still left
        vec<int> still_uncovered;
        for(size_t u=0;u<uncovered.size();u++){
            if(!sumHas(sums[uncovered[u]], PI)) still_uncovered.push_back(uncovered[u]);
        }

        chosen.push_back(PI);
        searchCovers(sums, chosen, literals + literalsOf(Petrick_PIs[PI]), still_uncovered, forbidden);
        chosen.pop_back();

        // every answer with this PI was found above, so forbid it for the next tries
        forbidden.set(PI);
        tried.push_back(PI);
    }

    // allow them again for the other branches
    for(size_t t=0;t<tried.size();t++) forbidden.reset(tried[t]);
}

// a sum with its number of PIs. The comparison is reversed so the max heap gives the smallest sum first
struct sumBySize{
    int size;
    int sum;
    bool operator>(const sumBySize& other) const{
        if(size != other.size) return size < other.size;
        return sum < other.sum;
    }
};

int BFM::NeededPIs_atLeast(const vec<vec<int> >& sums, const vec<int>& uncovered){
    /*
    The lower bound is the least number of PIs we still need
    uncovered sums that share no PIs need their own PI to cover them
    the number of sums that share no PIs is a lower bound on the PIs still needed
    example: uncovered sums {1,2}, {3}, {2,4}
            {1,2} and {3} share nothing -> at least 2 more PIs
            {2,4} shares P2 with {1,2}, so it is not counted
    */
    // taking smaller sums first usually gives a bigger lower bound, which is more optimized
    heap<sumBySize> by_size; // gives the sums ordered by the number of PIs each sum has
    for(size_t u=0;u<uncovered.size();u++){
        sumBySize entry = {(int)sums[uncovered[u]].size(), uncovered[u]};
        by_size.push(entry);
    }

    Bitset used((int)Petrick_PIs.size());
    int needed = 0;
    while(!by_size.empty()){
        const vec<int>& sum = sums[by_size.pop().sum];
        bool shares_PI = false;
        for(size_t k=0;k<sum.size();k++){
            if(used.test(sum[k])) shares_PI = true;
        }
        if(shares_PI) continue;
        for(size_t k=0;k<sum.size();k++) used.set(sum[k]);
        needed++;
    }
    return needed;
}

int BFM::BranchSum_withLeastPIs(const vec<vec<int> >& sums, const vec<int>& uncovered, const Bitset& forbidden){
    /*
    We choose the uncovered sum with the fewest PIs that are not fobidden.
    Branching on this keeps the search smaller and a sum with only on PI is forced to be taken (like secondary EPI)
    */
    int branch_sum = -1;
    int fewest = 2147483647;
    for(size_t u=0;u<uncovered.size();u++){
        int s = uncovered[u];
        int allowed = 0;
        for(size_t k=0;k<sums[s].size();k++){
            if(!forbidden.test(sums[s][k])) allowed++;
        }
        if(allowed == 0) return -1; // that means there is one sum where this branch can never cover. We cut the branch in this case as we need to cover all the sums
        if(allowed < fewest){
            fewest = allowed;
            branch_sum = s;
        }
    }
    return branch_sum;
}

void BFM::printExactSolutions(){
    ePI_printer("\nSecondary Essential Prime Implicants", Secondary_EPIs);
    printTermList("Minterms left for Petrik", remaining_minterms);
    ePI_printer("PIs left for Petrik", Petrick_PIs);
    for(size_t i = 0; i < Petriks_solutions.size(); i++){
        ePI_printer("Petrick solution " + std::to_string(i + 1), Petriks_solutions[i]);
    }

    std::cout << "Exact minimal expressions:" << std::endl;
    for(size_t i=0;i<exact_expressions.size();i++){
        std::cout << "Solution " << i + 1 << ": " << exact_expressions[i] << std::endl;
    }
    if(search_incomplete){
        std::cout << "(the search was stopped at its step limit, so these are the best found but not proven minimal)" << std::endl;
    }

    // compare the two covers
    std::cout << "\nGreedy cover: " << solutionSize() << " terms, " << solutionLiterals() << " literals" << std::endl;
    std::cout << "Exact cover:  " << exactSolutionSize() << " terms, " << exactSolutionLiterals() << " literals" << std::endl;
    if(solutionSize() == exactSolutionSize() && solutionLiterals() == exactSolutionLiterals()){
        std::cout << "The greedy cover is minimal for this function" << std::endl;
    }
    else{
        std::cout << "The greedy cover is not minimal for this function" << std::endl;
    }
}

int BFM::exactSolutionsCount(){
    return (int)solutions.size();
}

int BFM::exactSolutionSize(){
    if(solutions.empty()) return 0;
    return (int)solutions[0].size();
}

int BFM::exactSolutionLiterals(){
    if(solutions.empty()) return 0;
    int literals = 0;
    for(size_t i=0;i<solutions[0].size();i++) literals += literalsOf(solutions[0][i]);
    return literals;
}

std::string BFM::getExactExpression(int i){
    return exact_expressions[i];
}

bool BFM::exactSearchIncomplete(){
    return search_incomplete;
}
