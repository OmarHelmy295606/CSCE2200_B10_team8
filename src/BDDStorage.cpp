#include "../include/ds/BDDStorage.hpp"
#include "../include/ds/stack.hpp"
#include <cassert>

BDDStorage::BDDStorage(int numVars): n(numVars)
{
    nodes.push_back({n, 0, 0});
    nodes.push_back({n, 1, 1});
    refs.push_back(1);
    refs.push_back(1);
    gen = 0;
    // at the start, variable i sits at level i
    for(int i = 0; i < n; i++)
    {
        levelOf.push_back(i);
        varAt.push_back(i);
    }
}

int BDDStorage::mk(int v, int l, int h)
{
    if(l == h) return l;
    // children must sit at a deeper level than v
    assert(v >= 0 && v < n);
    assert(level(l) > levelOf[v] && level(h) > levelOf[v]);

    BDDNode node(v,l,h);
    int* id = uniqueTable.find(node);

    if(!id)
    {
        int nid;
        if(freeList.empty())
        {
            nid = nodes.size();
            nodes.push_back(node);
            refs.push_back(0);
        }
        else
        {
            nid = freeList.top();
            nodes[nid] = node;
            freeList.pop();
            refs[nid] = 0;
        }
        uniqueTable.insert(node, nid);
        refs[l]++;
        refs[h]++;
        return nid;
    }
    return *id;
}

int BDDStorage::variable(int v)
{
    return mk(v, 0, 1);
}

int BDDStorage::notvariable(int v)
{
    return mk(v, 1, 0);
}

int BDDStorage::getVar(int id) const
{
    return nodes[id].var;
}

int BDDStorage::getLow(int id) const
{
    return nodes[id].low;
}

int BDDStorage::getHigh(int id) const
{
    return nodes[id].high;
}

bool BDDStorage::isTerminal(int id) const
{
    return nodes[id].high == nodes[id].low;
}

int BDDStorage::size() const
{
    return nodes.size();
}

int BDDStorage::numVars() const
{
    return n;
}

int BDDStorage::level(int id) const
{
    if(isTerminal(id)) return n;
    return levelOf[nodes[id].var];
}

int BDDStorage::levelOfVar(int v) const
{
    return levelOf[v];
}

int BDDStorage::varAtLevel(int l) const
{
    return varAt[l];
}

int BDDStorage::nodesWithVar(int v) const
{
    int count = 0;
    for(int i = 2; i < (int)nodes.size(); i++)
    {
        if(!isFree(i) && nodes[i].var == v)
            count++;
    }
    return count;
}

int BDDStorage::fromTruthTableRec(const Bitset& tt, int lev, int row)
{
    if(lev == n)
    {
        if(tt.test(row)) return 1;
        else return 0;
    }

    int v = varAt[lev];
    int bit = 1 << (n - 1 - v);
    int low = fromTruthTableRec(tt, lev + 1, row);
    int high = fromTruthTableRec(tt, lev + 1, row | bit);
    return mk(v, low, high);
}

int BDDStorage::fromTruthTable(const Bitset& tt)
{
    return fromTruthTableRec(tt, 0, 0);
}

bool BDDStorage::evaluate(int root, int row) const
{
    while(!isTerminal(root))
    {
        int var = nodes[root].var;
        int next = (row >> (n-1-var)) &1;
        root = (next)? nodes[root].high: nodes[root].low;
    }
    return root==1;
}

int BDDStorage::countReachable(int root) const
{
    Bitset visitedNodes(size());
    stack<int> toVisit;
    int count = 0;

    visitedNodes.set(root);
    toVisit.push(root);
    count++;

    while(!toVisit.empty())
    {
        root = toVisit.top();
        toVisit.pop();

        int children[2] = {nodes[root].low, nodes[root].high};
        for(int c:children)
        {
            if(!visitedNodes.test(c))
            {
                count++;
                visitedNodes.set(c);
                toVisit.push(c);
            }
        }
    }
    return count;
}

void BDDStorage::ref(int id)
{
    refs[id]++;
}
void BDDStorage::deref(int id)
{
    refs[id]--;
}
int BDDStorage::refCount(int id) const
{
    return refs[id];
}

int BDDStorage::collectGarbage()
{
    stack<int> dead;

    for(int i=2; i<nodes.size(); i++)
    {
        if(refs[i]==0 && nodes[i].var != -1)
            dead.push(i);
    }

    int freeNodes = 0;
    while(!dead.empty())
    {
        int id = dead.top();
        dead.pop();

        uniqueTable.erase(nodes[id]);

        refs[nodes[id].low]--;
        if(refs[nodes[id].low] ==0 && nodes[id].low >1) dead.push(nodes[id].low);
        refs[nodes[id].high]--;
        if(refs[nodes[id].high] ==0 && nodes[id].high >1) dead.push(nodes[id].high);

        nodes[id].var = -1;
        freeNodes++;
        freeList.push(id);
    }

    if(freeNodes>0) gen++;
    return freeNodes;
}

int BDDStorage::generation() const
{
    return gen;
}
bool BDDStorage::isFree(int id) const
{
    return (nodes[id].var == -1);
}
int BDDStorage::liveNodes()const
{
    return size()-freeList.size();
}

void BDDStorage::swapLevels(int l)
{
    if(l < 0 || l >= n - 1) return;

    collectGarbage();

    int x = varAt[l];
    int y = varAt[l + 1];

    // find all live x-nodes that point to a y-node
    vec<int> xNodes;
    for(int i = 2; i < size(); i++)
    {
        if(isFree(i) || nodes[i].var != x) continue;
        int f0 = nodes[i].low;
        int f1 = nodes[i].high;
        bool hasY = (!isTerminal(f0) && nodes[f0].var == y) ||
                    (!isTerminal(f1) && nodes[f1].var == y);
        if(hasY) xNodes.push_back(i);
    }

    // swap x and y in the order arrays before calling mk
    varAt[l] = y;
    varAt[l + 1] = x;
    levelOf[y] = l;
    levelOf[x] = l + 1;

    // rewrite each affected node in place so its id stays the same
    for(size_t i = 0; i < xNodes.size(); i++)
    {
        int id = xNodes[i];
        int f0 = nodes[id].low;
        int f1 = nodes[id].high;

        int f00 = f0;
        int f01 = f0;
        if(!isTerminal(f0) && nodes[f0].var == y)
        {
            f00 = nodes[f0].low;
            f01 = nodes[f0].high;
        }

        int f10 = f1;
        int f11 = f1;
        if(!isTerminal(f1) && nodes[f1].var == y)
        {
            f10 = nodes[f1].low;
            f11 = nodes[f1].high;
        }

        uniqueTable.erase(nodes[id]);

        int newLow  = mk(x, f00, f10);
        int newHigh = mk(x, f01, f11);

        refs[newLow]++;
        refs[newHigh]++;
        refs[f0]--;
        refs[f1]--;

        nodes[id] = BDDNode(y, newLow, newHigh);
        uniqueTable.insert(nodes[id], id);
    }

    collectGarbage();
}