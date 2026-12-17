// =====================================================================
//  COMPUTER NETWORK CONNECTIVITY ANALYZER
//  CS-222 Data Structures & Algorithms - Semester Project
//
//  Compile:  g++ -std=c++11 -o analyzer network_analyzer.cpp
//  Run:      ./analyzer
//
//  Default logins (change them from the Admin menu):
//      admin     / admin123
//      engineer  / eng123
//      viewer    / view123
//
//  The code is split into 4 PARTS (one per group member):
//      PART 1 - Core network structure   (HashMap, Device, Edge, Graph)
//      PART 2 - Path algorithms          (Stack, Queue, MinHeap, BFS, DFS,
//                                         Dijkstra, all routes)
//      PART 3 - Failure analysis/reports (groups, critical devices, sorting,
//                                         time complexity comparison)
//      PART 4 - Users, files, menu, main()
//
//  Dependencies:  Part 2 and Part 3 only use the Graph from Part 1.
//                 Part 4 uses everything.
//
//  Note: device names, IPs and types are read with cin >>, so they
//  cannot contain spaces (use names like Router1 or PC-A).
// =====================================================================

#define _CRT_SECURE_NO_WARNINGS
#include <iostream>
#include <fstream>
#include <string>
#include <ctime>
#include <cstdlib>
#include <limits>
using namespace std;

// ---------------------------------------------------------------------
//  Shared constants (used by all parts)
// ---------------------------------------------------------------------
const int MAX_DEVICES = 100;       // maximum number of devices in the network
const int HASH_SIZE   = 101;       // number of buckets in the hash map
const int INF         = 1000000000; // "infinite" distance for Dijkstra


// =====================================================================
// =====================================================================
//  PART 1 - CORE NETWORK STRUCTURE
//  Hash map, Device, Edge (link) and the Graph (adjacency list).
//  Features: add / remove / update devices and links, fast lookup by
//            device name or IP address.
// =====================================================================
// =====================================================================

// ---------------------------------------------------------------------
//  HashMap: maps a string (device name or IP) to a device index.
//  Uses "separate chaining": each bucket is a linked list of nodes.
//  Average time for put / get / remove: O(1)
// ---------------------------------------------------------------------
struct HashNode {
    string key;
    int value;
    HashNode* next;
};

class HashMap {
private:
    HashNode* buckets[HASH_SIZE];

    // djb2 hash function: turns a string into a bucket number
    int hashFunction(const string& key) const {
        unsigned long long h = 5381;
        for (size_t i = 0; i < key.size(); i++)
            h = h * 33 + (unsigned char)key[i];
        return (int)(h % HASH_SIZE);
    }

public:
    HashMap() {
        for (int i = 0; i < HASH_SIZE; i++) buckets[i] = nullptr;
    }
    ~HashMap() { clear(); }
    HashMap(const HashMap&) = delete;
    HashMap& operator=(const HashMap&) = delete;

    // Insert a key (the caller makes sure the key is not already present)
    void put(const string& key, int value) {
        int b = hashFunction(key);
        HashNode* node = new HashNode;
        node->key = key;
        node->value = value;
        node->next = buckets[b];   // insert at the front of the bucket list
        buckets[b] = node;
    }

    // Return the stored value, or -1 if the key does not exist
    int get(const string& key) const {
        for (HashNode* n = buckets[hashFunction(key)]; n != nullptr; n = n->next)
            if (n->key == key) return n->value;
        return -1;
    }

    // Remove a key (does nothing if it is not there)
    void remove(const string& key) {
        int b = hashFunction(key);
        HashNode* prev = nullptr;
        HashNode* cur = buckets[b];
        while (cur != nullptr) {
            if (cur->key == key) {
                if (prev == nullptr) buckets[b] = cur->next;
                else prev->next = cur->next;
                delete cur;
                return;
            }
            prev = cur;
            cur = cur->next;
        }
    }

    // Delete everything
    void clear() {
        for (int i = 0; i < HASH_SIZE; i++) {
            HashNode* cur = buckets[i];
            while (cur != nullptr) {
                HashNode* nextNode = cur->next;
                delete cur;
                cur = nextNode;
            }
            buckets[i] = nullptr;
        }
    }
};

// ---------------------------------------------------------------------
//  Device: one computer, router, switch, server, printer, etc.
// ---------------------------------------------------------------------
struct Device {
    string name;
    string ip;
    string type;
    bool exists;   // false = this slot is empty (device was deleted)
    bool isUp;     // false = device is down (failure simulation)
};

// ---------------------------------------------------------------------
//  Edge: one link to a neighbour. Every device keeps a singly linked
//  list of edges (this is the "adjacency list").
// ---------------------------------------------------------------------
struct Edge {
    int to;        // index of the neighbour device
    int latency;   // time cost of the link in ms
    bool isUp;     // false = link is down (failure simulation)
    Edge* next;
};

// ---------------------------------------------------------------------
//  Graph: the whole network. Links are undirected, so every link is
//  stored twice (A->B and B->A).
// ---------------------------------------------------------------------
class Graph {
private:
    Device devices[MAX_DEVICES];
    Edge* adj[MAX_DEVICES];     // adj[i] = head of the edge list of device i
    int slotCount;              // how many slots have been used so far
    HashMap nameMap;            // device name -> index
    HashMap ipMap;              // device IP   -> index

    Edge* findEdge(int from, int to) const {
        for (Edge* e = adj[from]; e != nullptr; e = e->next)
            if (e->to == to) return e;
        return nullptr;
    }

    void addEdgeOneWay(int from, int to, int latency) {
        Edge* e = new Edge;
        e->to = to;
        e->latency = latency;
        e->isUp = true;
        e->next = adj[from];    // insert at the front of the list
        adj[from] = e;
    }

    void removeEdgeOneWay(int from, int to) {
        Edge* prev = nullptr;
        Edge* cur = adj[from];
        while (cur != nullptr) {
            if (cur->to == to) {
                if (prev == nullptr) adj[from] = cur->next;
                else prev->next = cur->next;
                delete cur;
                return;
            }
            prev = cur;
            cur = cur->next;
        }
    }

public:
    Graph() {
        slotCount = 0;
        for (int i = 0; i < MAX_DEVICES; i++) {
            adj[i] = nullptr;
            devices[i].exists = false;
            devices[i].isUp = true;
        }
    }
    ~Graph() { clear(); }
    Graph(const Graph&) = delete;
    Graph& operator=(const Graph&) = delete;

    // Remove everything from the network
    void clear() {
        for (int i = 0; i < slotCount; i++) {
            Edge* cur = adj[i];
            while (cur != nullptr) {
                Edge* nextEdge = cur->next;
                delete cur;
                cur = nextEdge;
            }
            adj[i] = nullptr;
            devices[i].exists = false;
            devices[i].isUp = true;
        }
        slotCount = 0;
        nameMap.clear();
        ipMap.clear();
    }

    // ----- simple getters (used by Parts 2, 3 and 4) -----
    int slots() const { return slotCount; }                  // loop i = 0 .. slots()-1
    bool deviceExists(int i) const { return devices[i].exists; }
    bool deviceUsable(int i) const { return devices[i].exists && devices[i].isUp; }
    const Device& getDevice(int i) const { return devices[i]; }
    Edge* firstEdge(int i) const { return adj[i]; }

    // A link can be used if the link is up AND the device at its far end is up
    bool linkUsable(const Edge* e) const {
        return e->isUp && deviceUsable(e->to);
    }

    int countDevices() const {
        int n = 0;
        for (int i = 0; i < slotCount; i++)
            if (devices[i].exists) n++;
        return n;
    }

    // Number of links of a device (counts links even if they are down)
    int degree(int i) const {
        int n = 0;
        for (Edge* e = adj[i]; e != nullptr; e = e->next) n++;
        return n;
    }

    // Find a device by NAME or IP. Returns its index, or -1 if not found.
    int findDevice(const string& key) const {
        int idx = nameMap.get(key);
        if (idx == -1) idx = ipMap.get(key);
        return idx;
    }

    // ----- add / remove / update devices -----
    bool addDevice(const string& name, const string& ip, const string& type) {
        if (nameMap.get(name) != -1) {
            cout << "Error: a device named " << name << " already exists.\n";
            return false;
        }
        if (ipMap.get(ip) != -1) {
            cout << "Error: the IP " << ip << " is already used by another device.\n";
            return false;
        }
        // reuse an empty slot if there is one, otherwise use a new slot
        int slot = -1;
        for (int i = 0; i < slotCount; i++) {
            if (!devices[i].exists) { slot = i; break; }
        }
        if (slot == -1) {
            if (slotCount >= MAX_DEVICES) {
                cout << "Error: the network is full (max " << MAX_DEVICES << " devices).\n";
                return false;
            }
            slot = slotCount++;
        }
        devices[slot].name = name;
        devices[slot].ip = ip;
        devices[slot].type = type;
        devices[slot].exists = true;
        devices[slot].isUp = true;
        adj[slot] = nullptr;
        nameMap.put(name, slot);
        ipMap.put(ip, slot);
        return true;
    }

    bool removeDevice(const string& key) {
        int idx = findDevice(key);
        if (idx == -1) {
            cout << "Error: device not found.\n";
            return false;
        }
        // delete every link that touches this device
        Edge* cur = adj[idx];
        while (cur != nullptr) {
            Edge* nextEdge = cur->next;
            removeEdgeOneWay(cur->to, idx);   // remove the reverse link
            delete cur;
            cur = nextEdge;
        }
        adj[idx] = nullptr;
        nameMap.remove(devices[idx].name);
        ipMap.remove(devices[idx].ip);
        devices[idx].exists = false;
        return true;
    }

    bool updateDevice(const string& key, const string& newIp, const string& newType) {
        int idx = findDevice(key);
        if (idx == -1) {
            cout << "Error: device not found.\n";
            return false;
        }
        if (newIp != devices[idx].ip) {
            if (ipMap.get(newIp) != -1) {
                cout << "Error: the IP " << newIp << " is already used by another device.\n";
                return false;
            }
            ipMap.remove(devices[idx].ip);
            ipMap.put(newIp, idx);
            devices[idx].ip = newIp;
        }
        devices[idx].type = newType;
        return true;
    }

    // ----- add / remove / update links -----
    bool addLink(const string& a, const string& b, int latency) {
        int x = findDevice(a);
        int y = findDevice(b);
        if (x == -1 || y == -1) {
            cout << "Error: one of the devices was not found.\n";
            return false;
        }
        if (x == y) {
            cout << "Error: a device cannot be linked to itself.\n";
            return false;
        }
        if (latency <= 0) {
            cout << "Error: latency must be greater than 0.\n";
            return false;
        }
        if (findEdge(x, y) != nullptr) {
            cout << "Error: these two devices are already linked.\n";
            return false;
        }
        addEdgeOneWay(x, y, latency);
        addEdgeOneWay(y, x, latency);
        return true;
    }

    bool removeLink(const string& a, const string& b) {
        int x = findDevice(a);
        int y = findDevice(b);
        if (x == -1 || y == -1 || findEdge(x, y) == nullptr) {
            cout << "Error: that link does not exist.\n";
            return false;
        }
        removeEdgeOneWay(x, y);
        removeEdgeOneWay(y, x);
        return true;
    }

    bool updateLink(const string& a, const string& b, int latency) {
        int x = findDevice(a);
        int y = findDevice(b);
        if (x == -1 || y == -1 || findEdge(x, y) == nullptr) {
            cout << "Error: that link does not exist.\n";
            return false;
        }
        if (latency <= 0) {
            cout << "Error: latency must be greater than 0.\n";
            return false;
        }
        findEdge(x, y)->latency = latency;
        findEdge(y, x)->latency = latency;
        return true;
    }

    // ----- device / link up and down (used for failure simulation) -----
    void setDeviceUpByIndex(int idx, bool up) { devices[idx].isUp = up; }

    bool setDeviceStatus(const string& key, bool up) {
        int idx = findDevice(key);
        if (idx == -1) {
            cout << "Error: device not found.\n";
            return false;
        }
        devices[idx].isUp = up;
        return true;
    }

    bool setLinkStatus(const string& a, const string& b, bool up) {
        int x = findDevice(a);
        int y = findDevice(b);
        if (x == -1 || y == -1 || findEdge(x, y) == nullptr) {
            cout << "Error: that link does not exist.\n";
            return false;
        }
        findEdge(x, y)->isUp = up;
        findEdge(y, x)->isUp = up;
        return true;
    }

    // ----- print the whole network -----
    void display() const {
        int n = countDevices();
        if (n == 0) {
            cout << "\nThe network is empty.\n";
            return;
        }
        cout << "\nDevices (" << n << "):\n";
        for (int i = 0; i < slotCount; i++) {
            if (!devices[i].exists) continue;
            cout << "  " << devices[i].name << "   IP " << devices[i].ip
                 << "   type " << devices[i].type
                 << "   [" << (devices[i].isUp ? "UP" : "DOWN") << "]\n";
        }
        cout << "\nLinks:\n";
        int linkCount = 0;
        for (int i = 0; i < slotCount; i++) {
            if (!devices[i].exists) continue;
            for (Edge* e = adj[i]; e != nullptr; e = e->next) {
                if (i < e->to) {   // print each link only once
                    cout << "  " << devices[i].name << " <-> " << devices[e->to].name
                         << "   latency " << e->latency << " ms"
                         << "   [" << (e->isUp ? "UP" : "DOWN") << "]\n";
                    linkCount++;
                }
            }
        }
        if (linkCount == 0) cout << "  (no links yet)\n";
    }
};


// =====================================================================
// =====================================================================
//  PART 2 - PATH ALGORITHMS
//  Stack, Queue, MinHeap (our own implementations), then:
//    - Reachability check with BFS (queue) and DFS (stack)
//    - Shortest path with Dijkstra's algorithm (min-heap)
//    - All possible routes with recursion (backtracking DFS)
//  Only devices/links that are UP are used by these algorithms.
// =====================================================================
// =====================================================================

// ---------------------------------------------------------------------
//  Stack (array based, LIFO). push / pop / isEmpty are all O(1).
// ---------------------------------------------------------------------
class Stack {
private:
    int data[MAX_DEVICES];
    int topIndex;

public:
    Stack() : topIndex(-1) {}
    bool isEmpty() const { return topIndex == -1; }
    void push(int value) {
        if (topIndex < MAX_DEVICES - 1) data[++topIndex] = value;
    }
    int pop() { return data[topIndex--]; }
};

// ---------------------------------------------------------------------
//  Queue (circular array based, FIFO). enqueue / dequeue are O(1).
// ---------------------------------------------------------------------
class Queue {
private:
    int data[MAX_DEVICES];
    int head;
    int count;

public:
    Queue() : head(0), count(0) {}
    bool isEmpty() const { return count == 0; }
    void enqueue(int value) {
        if (count < MAX_DEVICES) {
            data[(head + count) % MAX_DEVICES] = value;
            count++;
        }
    }
    int dequeue() {
        int value = data[head];
        head = (head + 1) % MAX_DEVICES;
        count--;
        return value;
    }
};

// ---------------------------------------------------------------------
//  MinHeap: always gives the item with the smallest distance first.
//  push / pop are O(log n). Used by Dijkstra.
// ---------------------------------------------------------------------
struct HeapItem {
    int node;
    int dist;
};

const int MAX_HEAP = MAX_DEVICES * MAX_DEVICES + MAX_DEVICES;

class MinHeap {
private:
    HeapItem data[MAX_HEAP];
    int size;

    void swapItems(int a, int b) {
        HeapItem temp = data[a];
        data[a] = data[b];
        data[b] = temp;
    }

public:
    MinHeap() : size(0) {}
    bool isEmpty() const { return size == 0; }

    void push(int node, int dist) {
        if (size >= MAX_HEAP) return;
        data[size].node = node;
        data[size].dist = dist;
        int i = size++;
        // move the new item up while it is smaller than its parent
        while (i > 0 && data[(i - 1) / 2].dist > data[i].dist) {
            swapItems(i, (i - 1) / 2);
            i = (i - 1) / 2;
        }
    }

    HeapItem pop() {
        HeapItem smallest = data[0];
        data[0] = data[--size];
        int i = 0;
        // move the item down while a child is smaller
        while (true) {
            int left = 2 * i + 1;
            int right = 2 * i + 2;
            int smallestIndex = i;
            if (left < size && data[left].dist < data[smallestIndex].dist) smallestIndex = left;
            if (right < size && data[right].dist < data[smallestIndex].dist) smallestIndex = right;
            if (smallestIndex == i) break;
            swapItems(i, smallestIndex);
            i = smallestIndex;
        }
        return smallest;
    }
};

// ---------------------------------------------------------------------
//  Reachability with BFS (uses a Queue). Time: O(V + E)
// ---------------------------------------------------------------------
bool reachableBFS(const Graph& g, int src, int dst) {
    if (!g.deviceUsable(src) || !g.deviceUsable(dst)) return false;

    bool visited[MAX_DEVICES] = { false };
    Queue q;
    q.enqueue(src);
    visited[src] = true;

    while (!q.isEmpty()) {
        int current = q.dequeue();
        if (current == dst) return true;
        for (Edge* e = g.firstEdge(current); e != nullptr; e = e->next) {
            if (g.linkUsable(e) && !visited[e->to]) {
                visited[e->to] = true;
                q.enqueue(e->to);
            }
        }
    }
    return false;
}

// ---------------------------------------------------------------------
//  Reachability with DFS (uses a Stack). Time: O(V + E)
// ---------------------------------------------------------------------
bool reachableDFS(const Graph& g, int src, int dst) {
    if (!g.deviceUsable(src) || !g.deviceUsable(dst)) return false;

    bool visited[MAX_DEVICES] = { false };
    Stack s;
    s.push(src);
    visited[src] = true;

    while (!s.isEmpty()) {
        int current = s.pop();
        if (current == dst) return true;
        for (Edge* e = g.firstEdge(current); e != nullptr; e = e->next) {
            if (g.linkUsable(e) && !visited[e->to]) {
                visited[e->to] = true;
                s.push(e->to);
            }
        }
    }
    return false;
}

// Prints the result of both searches
void showReachability(const Graph& g, int a, int b) {
    cout << "\nChecking connection: " << g.getDevice(a).name
         << " -> " << g.getDevice(b).name << "\n";
    if (!g.deviceUsable(a) || !g.deviceUsable(b))
        cout << "  Note: one of these devices is down.\n";
    cout << "  BFS (queue): " << (reachableBFS(g, a, b) ? "REACHABLE" : "NOT reachable") << "\n";
    cout << "  DFS (stack): " << (reachableDFS(g, a, b) ? "REACHABLE" : "NOT reachable") << "\n";
}

// ---------------------------------------------------------------------
//  Shortest path with Dijkstra's algorithm (uses a MinHeap).
//  Time: O((V + E) log V)
// ---------------------------------------------------------------------
void showShortestPath(const Graph& g, int src, int dst) {
    if (!g.deviceUsable(src) || !g.deviceUsable(dst)) {
        cout << "\nOne of these devices is down, so there is no path.\n";
        return;
    }

    int dist[MAX_DEVICES];     // best known latency from src
    int prev[MAX_DEVICES];     // previous device on the best path
    bool done[MAX_DEVICES];    // true when the best distance is final
    for (int i = 0; i < MAX_DEVICES; i++) {
        dist[i] = INF;
        prev[i] = -1;
        done[i] = false;
    }

    MinHeap heap;
    dist[src] = 0;
    heap.push(src, 0);

    while (!heap.isEmpty()) {
        HeapItem top = heap.pop();
        int u = top.node;
        if (done[u]) continue;          // skip outdated heap entries
        done[u] = true;

        for (Edge* e = g.firstEdge(u); e != nullptr; e = e->next) {
            if (!g.linkUsable(e)) continue;
            int v = e->to;
            if (dist[u] + e->latency < dist[v]) {
                dist[v] = dist[u] + e->latency;
                prev[v] = u;
                heap.push(v, dist[v]);
            }
        }
    }

    if (dist[dst] == INF) {
        cout << "\nNo path exists between " << g.getDevice(src).name
             << " and " << g.getDevice(dst).name << ".\n";
        return;
    }

    // The path was stored backwards (dst -> src). A Stack reverses it.
    Stack reversePath;
    for (int node = dst; node != -1; node = prev[node]) reversePath.push(node);

    cout << "\nShortest path: ";
    bool first = true;
    while (!reversePath.isEmpty()) {
        if (!first) cout << " -> ";
        cout << g.getDevice(reversePath.pop()).name;
        first = false;
    }
    cout << "\nTotal latency: " << dist[dst] << " ms\n";
}

// ---------------------------------------------------------------------
//  All possible routes (recursion + backtracking).
//  Worst case time is exponential, so we stop after MAX_ROUTES routes.
// ---------------------------------------------------------------------
const int MAX_ROUTES = 50;

void findAllRoutes(const Graph& g, int current, int target, bool visited[],
                   int path[], int pathLen, int latency, int& count) {
    if (count >= MAX_ROUTES) return;

    // base case: we reached the target, print this route
    if (current == target) {
        count++;
        cout << "  Route " << count << ": ";
        for (int i = 0; i < pathLen; i++) {
            if (i > 0) cout << " -> ";
            cout << g.getDevice(path[i]).name;
        }
        cout << "   (latency " << latency << " ms)\n";
        return;
    }

    // recursive case: try every usable neighbour we have not visited yet
    for (Edge* e = g.firstEdge(current); e != nullptr; e = e->next) {
        if (g.linkUsable(e) && !visited[e->to]) {
            visited[e->to] = true;           // choose
            path[pathLen] = e->to;
            findAllRoutes(g, e->to, target, visited, path, pathLen + 1,
                          latency + e->latency, count);
            visited[e->to] = false;          // un-choose (backtrack)
        }
    }
}

void showAllRoutes(const Graph& g, int src, int dst) {
    if (src == dst) {
        cout << "\nChoose two different devices.\n";
        return;
    }
    if (!g.deviceUsable(src) || !g.deviceUsable(dst)) {
        cout << "\nOne of these devices is down, so there are no routes.\n";
        return;
    }

    bool visited[MAX_DEVICES] = { false };
    int path[MAX_DEVICES];
    int count = 0;

    visited[src] = true;
    path[0] = src;

    cout << "\nAll routes from " << g.getDevice(src).name
         << " to " << g.getDevice(dst).name << ":\n";
    findAllRoutes(g, src, dst, visited, path, 1, 0, count);

    if (count == 0) cout << "  No route exists.\n";
    else if (count >= MAX_ROUTES) cout << "  (stopped after " << MAX_ROUTES << " routes)\n";
    else cout << "  Total routes found: " << count << "\n";
}


// =====================================================================
// =====================================================================
//  PART 3 - FAILURE ANALYSIS AND REPORTS
//    - Network groups (connected components) with recursive DFS
//    - Simulate / restore a device or link failure
//    - Critical devices (single points of failure)
//    - Sorting: Bubble, Insertion, Merge sort (with comparison counters)
//    - Reports sorted by connections or latency
//    - Time complexity comparison
// =====================================================================
// =====================================================================

// ---------------------------------------------------------------------
//  Network groups (connected components).
//  markGroup() is a recursive DFS that gives every device in one
//  connected piece of the network the same group number.
// ---------------------------------------------------------------------
void markGroup(const Graph& g, int node, int groupId[], int id) {
    groupId[node] = id;
    for (Edge* e = g.firstEdge(node); e != nullptr; e = e->next) {
        if (g.linkUsable(e) && groupId[e->to] == -1)
            markGroup(g, e->to, groupId, id);
    }
}

// Fills groupId[] and returns how many groups there are. Time: O(V + E)
// Devices that are down get groupId = -1 (they are not part of any group).
int findGroups(const Graph& g, int groupId[]) {
    for (int i = 0; i < MAX_DEVICES; i++) groupId[i] = -1;
    int groups = 0;
    for (int i = 0; i < g.slots(); i++) {
        if (g.deviceUsable(i) && groupId[i] == -1) {
            markGroup(g, i, groupId, groups);
            groups++;
        }
    }
    return groups;
}

void showNetworkGroups(const Graph& g) {
    int groupId[MAX_DEVICES];
    int groups = findGroups(g, groupId);

    cout << "\nNetwork groups (devices that can talk to each other): " << groups << "\n";
    for (int gr = 0; gr < groups; gr++) {
        cout << "  Group " << (gr + 1) << ": ";
        bool first = true;
        for (int i = 0; i < g.slots(); i++) {
            if (groupId[i] == gr) {
                if (!first) cout << ", ";
                cout << g.getDevice(i).name;
                first = false;
            }
        }
        cout << "\n";
    }

    bool firstDown = true;
    for (int i = 0; i < g.slots(); i++) {
        if (g.deviceExists(i) && !g.getDevice(i).isUp) {
            cout << (firstDown ? "  Devices that are DOWN: " : ", ") << g.getDevice(i).name;
            firstDown = false;
        }
    }
    if (!firstDown) cout << "\n";

    if (groups > 1) cout << "  WARNING: the network is split into " << groups << " separate parts!\n";
}

// ---------------------------------------------------------------------
//  Failure simulation: take a device / link down or bring it back up,
//  then show what the network looks like now.
// ---------------------------------------------------------------------
bool changeDeviceStatus(Graph& g, const string& key, bool up) {
    if (!g.setDeviceStatus(key, up)) return false;
    cout << "\nDevice " << g.getDevice(g.findDevice(key)).name
         << " is now " << (up ? "UP (restored)." : "DOWN.") << "\n";
    showNetworkGroups(g);
    return true;
}

bool changeLinkStatus(Graph& g, const string& a, const string& b, bool up) {
    if (!g.setLinkStatus(a, b, up)) return false;
    cout << "\nLink " << g.getDevice(g.findDevice(a)).name << " <-> "
         << g.getDevice(g.findDevice(b)).name
         << " is now " << (up ? "UP (restored)." : "DOWN.") << "\n";
    showNetworkGroups(g);
    return true;
}

// ---------------------------------------------------------------------
//  Critical devices: a device is critical if taking it down splits the
//  network into MORE groups than before.
//  Method: switch each device off one by one, count the groups, switch
//  it back on. Time: O(V * (V + E))
// ---------------------------------------------------------------------
void findCriticalDevices(Graph& g) {
    int groupId[MAX_DEVICES];
    int baseline = findGroups(g, groupId);
    bool foundAny = false;

    cout << "\nCritical devices (their failure would split the network):\n";
    for (int i = 0; i < g.slots(); i++) {
        if (!g.deviceUsable(i)) continue;

        g.setDeviceUpByIndex(i, false);          // pretend it fails
        int after = findGroups(g, groupId);
        g.setDeviceUpByIndex(i, true);           // put it back

        if (after > baseline) {
            cout << "  - " << g.getDevice(i).name << " (network would split into "
                 << after << " groups)\n";
            foundAny = true;
        }
    }
    if (!foundAny) cout << "  None. No single device failure splits the network.\n";
}

// ---------------------------------------------------------------------
//  Sorting algorithms. Each one counts its comparisons so we can compare
//  their speed. SortItem = a device index + the value we sort by.
//  descending = true  -> biggest value first
// ---------------------------------------------------------------------
struct SortItem {
    int device;
    double value;
};

// true if a should stay before b (ties keep the original order = stable)
bool inOrder(const SortItem& a, const SortItem& b, bool descending) {
    return descending ? (a.value >= b.value) : (a.value <= b.value);
}

// Bubble sort: O(n^2)
void bubbleSort(SortItem items[], int n, bool descending, long long& comparisons) {
    for (int i = 0; i < n - 1; i++) {
        bool swapped = false;
        for (int j = 0; j < n - i - 1; j++) {
            comparisons++;
            if (!inOrder(items[j], items[j + 1], descending)) {
                SortItem temp = items[j];
                items[j] = items[j + 1];
                items[j + 1] = temp;
                swapped = true;
            }
        }
        if (!swapped) break;   // already sorted
    }
}

// Insertion sort: O(n^2) worst case, O(n) if already sorted
void insertionSort(SortItem items[], int n, bool descending, long long& comparisons) {
    for (int i = 1; i < n; i++) {
        SortItem key = items[i];
        int j = i - 1;
        while (j >= 0) {
            comparisons++;
            if (!inOrder(items[j], key, descending)) {
                items[j + 1] = items[j];   // shift right
                j--;
            } else {
                break;
            }
        }
        items[j + 1] = key;
    }
}

// Merge sort: O(n log n). Uses recursion: split, sort halves, merge.
void mergeSortRange(SortItem items[], SortItem temp[], int left, int right,
                    bool descending, long long& comparisons) {
    if (left >= right) return;             // base case: 0 or 1 item
    int mid = (left + right) / 2;
    mergeSortRange(items, temp, left, mid, descending, comparisons);
    mergeSortRange(items, temp, mid + 1, right, descending, comparisons);

    // merge the two sorted halves into temp[]
    int i = left, j = mid + 1, k = left;
    while (i <= mid && j <= right) {
        comparisons++;
        if (inOrder(items[i], items[j], descending)) temp[k++] = items[i++];
        else temp[k++] = items[j++];
    }
    while (i <= mid) temp[k++] = items[i++];
    while (j <= right) temp[k++] = items[j++];
    for (k = left; k <= right; k++) items[k] = temp[k];
}

void mergeSort(SortItem items[], int n, bool descending, long long& comparisons) {
    if (n <= 1) return;
    SortItem* temp = new SortItem[n];
    mergeSortRange(items, temp, 0, n - 1, descending, comparisons);
    delete[] temp;
}

// ---------------------------------------------------------------------
//  Reports: devices sorted by number of connections or average latency
// ---------------------------------------------------------------------
// Average latency of all links of a device (-1 if it has no links)
double averageLatency(const Graph& g, int device) {
    int total = 0, count = 0;
    for (Edge* e = g.firstEdge(device); e != nullptr; e = e->next) {
        total += e->latency;
        count++;
    }
    return count == 0 ? -1.0 : (double)total / count;
}

void showReport(const Graph& g, bool byConnections) {
    SortItem items[MAX_DEVICES];
    int n = 0;
    for (int i = 0; i < g.slots(); i++) {
        if (!g.deviceExists(i)) continue;
        if (byConnections) {
            items[n].device = i;
            items[n].value = g.degree(i);
            n++;
        } else {
            double avg = averageLatency(g, i);
            if (avg >= 0) {                  // skip devices with no links
                items[n].device = i;
                items[n].value = avg;
                n++;
            }
        }
    }
    if (n == 0) {
        cout << "\nNothing to report yet.\n";
        return;
    }

    long long comparisons = 0;
    // most connections first / lowest latency first
    mergeSort(items, n, byConnections, comparisons);

    if (byConnections) cout << "\nDevices sorted by number of connections (most first):\n";
    else cout << "\nDevices sorted by average link latency (lowest first):\n";
    for (int i = 0; i < n; i++) {
        cout << "  " << (i + 1) << ". " << g.getDevice(items[i].device).name << "  -  ";
        if (byConnections) cout << (int)items[i].value << " link(s)\n";
        else cout << items[i].value << " ms\n";
    }
    cout << "  (sorted with Merge Sort)\n";
}

// ---------------------------------------------------------------------
//  Time complexity comparison
// ---------------------------------------------------------------------
// Runs all three sorts on copies of the same data and prints comparisons
void compareSorts(const char* label, const SortItem source[], int n) {
    SortItem* a = new SortItem[n];
    SortItem* b = new SortItem[n];
    SortItem* c = new SortItem[n];
    for (int i = 0; i < n; i++) a[i] = b[i] = c[i] = source[i];

    long long bubbleComps = 0, insertionComps = 0, mergeComps = 0;
    bubbleSort(a, n, false, bubbleComps);
    insertionSort(b, n, false, insertionComps);
    mergeSort(c, n, false, mergeComps);

    cout << "\n" << label << " (n = " << n << "), number of comparisons:\n";
    cout << "  Bubble sort    : " << bubbleComps << "\n";
    cout << "  Insertion sort : " << insertionComps << "\n";
    cout << "  Merge sort     : " << mergeComps << "\n";

    delete[] a;
    delete[] b;
    delete[] c;
}

void showComplexity(const Graph& g) {
    cout << "\n---------- TIME COMPLEXITY (V = devices, E = links) ----------\n";
    cout << "  Hash map lookup (name / IP)      O(1) on average\n";
    cout << "  Reachability (BFS / DFS)         O(V + E)\n";
    cout << "  Shortest path (Dijkstra + heap)  O((V + E) log V)\n";
    cout << "  All routes (recursion)           exponential in the worst case\n";
    cout << "  Network groups (recursive DFS)   O(V + E)\n";
    cout << "  Critical devices                 O(V * (V + E))\n";
    cout << "  Bubble sort / Insertion sort     O(n^2)\n";
    cout << "  Merge sort                       O(n log n)\n";

    // 1) real data from the current network (devices sorted by connections)
    SortItem items[MAX_DEVICES];
    int n = 0;
    for (int i = 0; i < g.slots(); i++) {
        if (g.deviceExists(i)) {
            items[n].device = i;
            items[n].value = g.degree(i);
            n++;
        }
    }
    if (n >= 2) compareSorts("Your network", items, n);

    // 2) bigger test: 1000 pseudo-random numbers
    const int BIG = 1000;
    SortItem* big = new SortItem[BIG];
    unsigned long long seed = 12345;
    for (int i = 0; i < BIG; i++) {
        seed = (seed * 1103515245ULL + 12345ULL) % 2147483648ULL;
        big[i].device = i;
        big[i].value = (double)(seed % 10000);
    }
    compareSorts("Benchmark with random data", big, BIG);
    delete[] big;
    cout << "\nMerge sort needs far fewer comparisons as the data gets bigger.\n";
}


// =====================================================================
// =====================================================================
//  PART 4 - USERS, FILES, MENU AND MAIN
//    - Role-based login (Admin / Network Engineer / Viewer)
//    - Save / load the network and keep an activity log (file handling)
//    - Console menu that connects everything together
// =====================================================================
// =====================================================================

const string NETWORK_FILE = "network.txt";
const string USER_FILE    = "users.txt";
const string LOG_FILE     = "network_log.txt";

// ---------------------------------------------------------------------
//  Users and roles. A higher role number means more permissions.
// ---------------------------------------------------------------------
enum Role { VIEWER = 1, ENGINEER = 2, ADMIN = 3 };

string roleName(int role) {
    if (role == ADMIN) return "Admin";
    if (role == ENGINEER) return "Network Engineer";
    return "Viewer";
}

// Simple djb2 password hash (so passwords are not stored as plain text).
// This is for learning only - it is NOT real security.
unsigned long long hashPassword(const string& password) {
    unsigned long long h = 5381;
    for (size_t i = 0; i < password.size(); i++)
        h = h * 33 + (unsigned char)password[i];
    return h;
}

struct User {
    string username;
    unsigned long long passHash;
    int role;
};

const int MAX_USERS = 20;

class UserManager {
private:
    User users[MAX_USERS];
    int count;

    int findUser(const string& username) const {
        for (int i = 0; i < count; i++)
            if (users[i].username == username) return i;
        return -1;
    }

public:
    UserManager() : count(0) {}

    // Save all users to users.txt
    void save() const {
        ofstream out(USER_FILE);
        for (int i = 0; i < count; i++)
            out << users[i].username << " " << users[i].passHash << " " << users[i].role << "\n";
    }

    // Load users from users.txt (creates the 3 default users if the file is missing)
    void load() {
        count = 0;
        ifstream in(USER_FILE);
        if (in) {
            string name;
            unsigned long long hash;
            int role;
            while (count < MAX_USERS && (in >> name >> hash >> role)) {
                users[count].username = name;
                users[count].passHash = hash;
                users[count].role = role;
                count++;
            }
        }
        if (count == 0) {
            addUser("admin", "admin123", ADMIN);
            addUser("engineer", "eng123", ENGINEER);
            addUser("viewer", "view123", VIEWER);
        }
    }

    // Returns the user's role if the login is correct, otherwise 0
    int login(const string& username, const string& password) const {
        int i = findUser(username);
        if (i != -1 && users[i].passHash == hashPassword(password)) return users[i].role;
        return 0;
    }

    bool addUser(const string& username, const string& password, int role) {
        if (findUser(username) != -1) {
            cout << "Error: that username already exists.\n";
            return false;
        }
        if (count >= MAX_USERS) {
            cout << "Error: user limit reached.\n";
            return false;
        }
        if (role < VIEWER || role > ADMIN) {
            cout << "Error: invalid role.\n";
            return false;
        }
        users[count].username = username;
        users[count].passHash = hashPassword(password);
        users[count].role = role;
        count++;
        save();
        return true;
    }

    bool removeUser(const string& username, const string& currentUser) {
        int i = findUser(username);
        if (i == -1) {
            cout << "Error: user not found.\n";
            return false;
        }
        if (username == currentUser) {
            cout << "Error: you cannot remove the account you are logged in with.\n";
            return false;
        }
        for (int j = i; j < count - 1; j++) users[j] = users[j + 1];   // shift left
        count--;
        save();
        return true;
    }

    void list() const {
        cout << "\nUsers:\n";
        for (int i = 0; i < count; i++)
            cout << "  " << users[i].username << "  -  " << roleName(users[i].role) << "\n";
    }
};

// ---------------------------------------------------------------------
//  File handling: save / load the network
//  File format:
//      <number of devices>
//      name ip type up(1/0)           (one line per device)
//      <number of links>
//      deviceA deviceB latency up(1/0) (one line per link)
// ---------------------------------------------------------------------
bool saveNetwork(const Graph& g, const string& filename) {
    ofstream out(filename);
    if (!out) return false;

    out << g.countDevices() << "\n";
    for (int i = 0; i < g.slots(); i++) {
        if (!g.deviceExists(i)) continue;
        const Device& d = g.getDevice(i);
        out << d.name << " " << d.ip << " " << d.type << " " << (d.isUp ? 1 : 0) << "\n";
    }

    int linkCount = 0;
    for (int i = 0; i < g.slots(); i++) {
        if (!g.deviceExists(i)) continue;
        for (Edge* e = g.firstEdge(i); e != nullptr; e = e->next)
            if (i < e->to) linkCount++;
    }
    out << linkCount << "\n";
    for (int i = 0; i < g.slots(); i++) {
        if (!g.deviceExists(i)) continue;
        for (Edge* e = g.firstEdge(i); e != nullptr; e = e->next) {
            if (i < e->to) {
                out << g.getDevice(i).name << " " << g.getDevice(e->to).name << " "
                    << e->latency << " " << (e->isUp ? 1 : 0) << "\n";
            }
        }
    }
    return true;
}

bool loadNetwork(Graph& g, const string& filename) {
    ifstream in(filename);
    if (!in) return false;          // file does not exist: keep current network

    g.clear();
    int deviceCount;
    if (!(in >> deviceCount)) return false;
    for (int k = 0; k < deviceCount; k++) {
        string name, ip, type;
        int up;
        if (!(in >> name >> ip >> type >> up)) return false;
        g.addDevice(name, ip, type);
        g.setDeviceStatus(name, up == 1);
    }

    int linkCount;
    if (!(in >> linkCount)) return false;
    for (int k = 0; k < linkCount; k++) {
        string a, b;
        int latency, up;
        if (!(in >> a >> b >> latency >> up)) return false;
        g.addLink(a, b, latency);
        g.setLinkStatus(a, b, up == 1);
    }
    return true;
}

// A small ready-made network for demos and testing
void loadSampleNetwork(Graph& g) {
    g.clear();
    g.addDevice("Router1", "192.168.1.1", "router");
    g.addDevice("Switch1", "192.168.1.2", "switch");
    g.addDevice("PC-A", "192.168.1.10", "pc");
    g.addDevice("PC-B", "192.168.1.11", "pc");
    g.addDevice("Server", "192.168.1.50", "server");
    g.addDevice("Printer", "192.168.1.60", "printer");

    g.addLink("Router1", "Switch1", 2);
    g.addLink("Router1", "Server", 5);
    g.addLink("Switch1", "Server", 4);
    g.addLink("Switch1", "PC-A", 1);
    g.addLink("Switch1", "PC-B", 1);
    g.addLink("PC-A", "PC-B", 3);
    g.addLink("Switch1", "Printer", 3);
}

// ---------------------------------------------------------------------
//  Activity log (appends one line per action with date and time)
// ---------------------------------------------------------------------
void logAction(const string& username, const string& action) {
    ofstream out(LOG_FILE, ios::app);
    if (!out) return;
    time_t now = time(nullptr);
    string timeText = ctime(&now);
    if (!timeText.empty() && timeText[timeText.size() - 1] == '\n')
        timeText.erase(timeText.size() - 1);
    out << "[" << timeText << "] " << username << ": " << action << "\n";
}

void showLog() {
    ifstream in(LOG_FILE);
    if (!in) {
        cout << "\nThe log is empty.\n";
        return;
    }
    cout << "\n----- Activity log -----\n";
    string line;
    while (getline(in, line)) cout << line << "\n";
}

// ---------------------------------------------------------------------
//  Input helpers (safe reading from the keyboard)
// ---------------------------------------------------------------------
int readInt(const string& prompt) {
    int value;
    while (true) {
        cout << prompt;
        if (cin >> value) return value;
        if (cin.eof()) exit(0);
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        cout << "Please enter a number.\n";
    }
}

string readWord(const string& prompt) {
    string word;
    cout << prompt;
    if (!(cin >> word)) exit(0);
    return word;
}

bool askYesNo(const string& prompt) {
    string answer = readWord(prompt + " (y/n): ");
    return answer == "y" || answer == "Y";
}

// Asks for a device name or IP, returns its index or -1 if not found
int askDevice(const Graph& g, const string& prompt) {
    int idx = g.findDevice(readWord(prompt));
    if (idx == -1) cout << "Error: device not found.\n";
    return idx;
}

// ---------------------------------------------------------------------
//  Menu: every item has a minimum role needed to see it
// ---------------------------------------------------------------------
enum Action {
    ACT_VIEW = 1, ACT_REPORT_CONN, ACT_REPORT_LAT,
    ACT_REACH, ACT_SHORTEST, ACT_ALL_ROUTES,
    ACT_FAIL_DEVICE, ACT_FAIL_LINK, ACT_RESTORE_DEVICE, ACT_RESTORE_LINK,
    ACT_GROUPS, ACT_CRITICAL, ACT_COMPLEXITY,
    ACT_ADD_DEVICE, ACT_REMOVE_DEVICE, ACT_UPDATE_DEVICE,
    ACT_ADD_LINK, ACT_REMOVE_LINK, ACT_UPDATE_LINK,
    ACT_ADD_USER, ACT_REMOVE_USER, ACT_LIST_USERS,
    ACT_SAVE, ACT_LOAD, ACT_SAMPLE, ACT_VIEW_LOG
};

struct MenuItem {
    int id;
    const char* text;
    int minRole;
};

const MenuItem MENU[] = {
    // Viewer and above
    { ACT_VIEW,           "View network topology",                    VIEWER },
    { ACT_REPORT_CONN,    "Report: devices sorted by connections",    VIEWER },
    { ACT_REPORT_LAT,     "Report: devices sorted by latency",        VIEWER },
    // Network Engineer and above
    { ACT_REACH,          "Check if two devices can reach each other", ENGINEER },
    { ACT_SHORTEST,       "Shortest path between two devices",        ENGINEER },
    { ACT_ALL_ROUTES,     "Show all routes between two devices",      ENGINEER },
    { ACT_FAIL_DEVICE,    "Simulate device failure",                  ENGINEER },
    { ACT_FAIL_LINK,      "Simulate link failure",                    ENGINEER },
    { ACT_RESTORE_DEVICE, "Restore a device",                         ENGINEER },
    { ACT_RESTORE_LINK,   "Restore a link",                           ENGINEER },
    { ACT_GROUPS,         "Show network groups",                      ENGINEER },
    { ACT_CRITICAL,       "Find critical devices",                    ENGINEER },
    { ACT_COMPLEXITY,     "Time complexity comparison",               ENGINEER },
    // Admin only
    { ACT_ADD_DEVICE,     "Add device",                               ADMIN },
    { ACT_REMOVE_DEVICE,  "Remove device",                            ADMIN },
    { ACT_UPDATE_DEVICE,  "Update device",                            ADMIN },
    { ACT_ADD_LINK,       "Add link",                                 ADMIN },
    { ACT_REMOVE_LINK,    "Remove link",                              ADMIN },
    { ACT_UPDATE_LINK,    "Update link latency",                      ADMIN },
    { ACT_ADD_USER,       "Add user",                                 ADMIN },
    { ACT_REMOVE_USER,    "Remove user",                              ADMIN },
    { ACT_LIST_USERS,     "List users",                               ADMIN },
    { ACT_SAVE,           "Save network to file",                     ADMIN },
    { ACT_LOAD,           "Load network from file",                   ADMIN },
    { ACT_SAMPLE,         "Load sample network",                      ADMIN },
    { ACT_VIEW_LOG,       "View activity log",                        ADMIN }
};
const int MENU_SIZE = sizeof(MENU) / sizeof(MENU[0]);

// Runs the chosen menu action.
// Returns true if the network was changed (so we can warn about unsaved changes).
bool handleAction(int action, Graph& g, UserManager& users, const string& username) {
    switch (action) {

    // ----- Viewer actions -----
    case ACT_VIEW:
        g.display();
        break;
    case ACT_REPORT_CONN:
        showReport(g, true);
        break;
    case ACT_REPORT_LAT:
        showReport(g, false);
        break;

    // ----- Network Engineer actions -----
    case ACT_REACH: {
        int a = askDevice(g, "From device (name or IP): ");
        if (a == -1) break;
        int b = askDevice(g, "To device (name or IP): ");
        if (b == -1) break;
        showReachability(g, a, b);
        break;
    }
    case ACT_SHORTEST: {
        int a = askDevice(g, "From device (name or IP): ");
        if (a == -1) break;
        int b = askDevice(g, "To device (name or IP): ");
        if (b == -1) break;
        showShortestPath(g, a, b);
        break;
    }
    case ACT_ALL_ROUTES: {
        int a = askDevice(g, "From device (name or IP): ");
        if (a == -1) break;
        int b = askDevice(g, "To device (name or IP): ");
        if (b == -1) break;
        showAllRoutes(g, a, b);
        break;
    }
    case ACT_FAIL_DEVICE: {
        string name = readWord("Device to bring DOWN: ");
        if (changeDeviceStatus(g, name, false))
            logAction(username, "Simulated failure of device " + name);
        break;
    }
    case ACT_FAIL_LINK: {
        string a = readWord("First device of the link: ");
        string b = readWord("Second device of the link: ");
        if (changeLinkStatus(g, a, b, false))
            logAction(username, "Simulated failure of link " + a + " <-> " + b);
        break;
    }
    case ACT_RESTORE_DEVICE: {
        string name = readWord("Device to bring UP: ");
        if (changeDeviceStatus(g, name, true))
            logAction(username, "Restored device " + name);
        break;
    }
    case ACT_RESTORE_LINK: {
        string a = readWord("First device of the link: ");
        string b = readWord("Second device of the link: ");
        if (changeLinkStatus(g, a, b, true))
            logAction(username, "Restored link " + a + " <-> " + b);
        break;
    }
    case ACT_GROUPS:
        showNetworkGroups(g);
        break;
    case ACT_CRITICAL:
        findCriticalDevices(g);
        break;
    case ACT_COMPLEXITY:
        showComplexity(g);
        break;

    // ----- Admin actions -----
    case ACT_ADD_DEVICE: {
        string name = readWord("Device name (no spaces): ");
        string ip = readWord("IP address: ");
        string type = readWord("Type (router/switch/pc/server/...): ");
        if (g.addDevice(name, ip, type)) {
            cout << "Device added.\n";
            logAction(username, "Added device " + name);
            return true;
        }
        break;
    }
    case ACT_REMOVE_DEVICE: {
        string name = readWord("Device to remove (name or IP): ");
        if (g.removeDevice(name)) {
            cout << "Device removed (and all its links).\n";
            logAction(username, "Removed device " + name);
            return true;
        }
        break;
    }
    case ACT_UPDATE_DEVICE: {
        string name = readWord("Device to update (name or IP): ");
        string ip = readWord("New IP address: ");
        string type = readWord("New type: ");
        if (g.updateDevice(name, ip, type)) {
            cout << "Device updated.\n";
            logAction(username, "Updated device " + name);
            return true;
        }
        break;
    }
    case ACT_ADD_LINK: {
        string a = readWord("First device: ");
        string b = readWord("Second device: ");
        int latency = readInt("Latency in ms: ");
        if (g.addLink(a, b, latency)) {
            cout << "Link added.\n";
            logAction(username, "Added link " + a + " <-> " + b);
            return true;
        }
        break;
    }
    case ACT_REMOVE_LINK: {
        string a = readWord("First device: ");
        string b = readWord("Second device: ");
        if (g.removeLink(a, b)) {
            cout << "Link removed.\n";
            logAction(username, "Removed link " + a + " <-> " + b);
            return true;
        }
        break;
    }
    case ACT_UPDATE_LINK: {
        string a = readWord("First device: ");
        string b = readWord("Second device: ");
        int latency = readInt("New latency in ms: ");
        if (g.updateLink(a, b, latency)) {
            cout << "Link updated.\n";
            logAction(username, "Updated latency of link " + a + " <-> " + b);
            return true;
        }
        break;
    }
    case ACT_ADD_USER: {
        string name = readWord("New username: ");
        string password = readWord("Password: ");
        int role = readInt("Role (1 = Viewer, 2 = Network Engineer, 3 = Admin): ");
        if (users.addUser(name, password, role)) {
            cout << "User added.\n";
            logAction(username, "Added user " + name);
        }
        break;
    }
    case ACT_REMOVE_USER: {
        string name = readWord("Username to remove: ");
        if (users.removeUser(name, username)) {
            cout << "User removed.\n";
            logAction(username, "Removed user " + name);
        }
        break;
    }
    case ACT_LIST_USERS:
        users.list();
        break;
    case ACT_SAVE:
        if (saveNetwork(g, NETWORK_FILE)) {
            cout << "Network saved to " << NETWORK_FILE << ".\n";
            logAction(username, "Saved the network");
        } else {
            cout << "Error: could not write the file.\n";
        }
        break;
    case ACT_LOAD:
        if (askYesNo("This replaces the current network. Continue?")) {
            if (loadNetwork(g, NETWORK_FILE)) {
                cout << "Network loaded from " << NETWORK_FILE << ".\n";
                logAction(username, "Loaded the network from file");
            } else {
                cout << "Error: could not read " << NETWORK_FILE << " correctly.\n";
            }
        }
        break;
    case ACT_SAMPLE:
        if (askYesNo("This replaces the current network. Continue?")) {
            loadSampleNetwork(g);
            cout << "Sample network loaded.\n";
            logAction(username, "Loaded the sample network");
            return true;
        }
        break;
    case ACT_VIEW_LOG:
        showLog();
        break;
    }
    return false;
}

// One logged-in session: shows the menu for this role until logout
void runSession(Graph& g, UserManager& users, const string& username, int role) {
    bool unsaved = false;
    logAction(username, "Logged in");

    while (true) {
        int visible[MENU_SIZE];     // menu items this role is allowed to see
        int n = 0;

        cout << "\n===== MENU - " << username << " (" << roleName(role) << ") =====\n";
        for (int i = 0; i < MENU_SIZE; i++) {
            if (role >= MENU[i].minRole) {
                visible[n++] = i;
                cout << " " << n << ". " << MENU[i].text << "\n";
            }
        }
        cout << " 0. Logout\n";

        int choice = readInt("Choose: ");
        if (choice == 0) {
            if (role == ADMIN && unsaved && askYesNo("You have unsaved changes. Save now?")) {
                if (saveNetwork(g, NETWORK_FILE)) {
                    cout << "Network saved.\n";
                    logAction(username, "Saved the network");
                }
            }
            logAction(username, "Logged out");
            return;
        }
        if (choice < 1 || choice > n) {
            cout << "Invalid choice.\n";
            continue;
        }

        int action = MENU[visible[choice - 1]].id;
        if (handleAction(action, g, users, username)) unsaved = true;
        if (action == ACT_SAVE) unsaved = false;
    }
}

// ---------------------------------------------------------------------
//  main: login screen
// ---------------------------------------------------------------------
int main() {
    Graph network;
    UserManager users;
    users.load();

    cout << "==============================================\n";
    cout << "   COMPUTER NETWORK CONNECTIVITY ANALYZER\n";
    cout << "==============================================\n";
    if (loadNetwork(network, NETWORK_FILE))
        cout << "Loaded the saved network from " << NETWORK_FILE << ".\n";

    while (true) {
        cout << "\n1. Login\n0. Exit\n";
        int choice = readInt("Choose: ");
        if (choice == 0) break;
        if (choice != 1) {
            cout << "Invalid choice.\n";
            continue;
        }

        // up to 3 login attempts
        bool loggedIn = false;
        for (int attempt = 1; attempt <= 3 && !loggedIn; attempt++) {
            string username = readWord("Username: ");
            string password = readWord("Password: ");
            int role = users.login(username, password);
            if (role != 0) {
                loggedIn = true;
                cout << "\nWelcome, " << username << "!\n";
                runSession(network, users, username, role);
            } else {
                cout << "Wrong username or password (" << attempt << "/3).\n";
            }
        }
    }

    cout << "Goodbye!\n";
    return 0;
}
