#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>
#include <stdexcept>

namespace minisql {
class Index {
    using Key = std::int64_t;
    using Id = std::size_t;
    struct Node {
        bool leaf = true;
        std::vector<Key> keys;
        std::vector<Id> links;
        Id next = 0;
        Id child(Key k) const {
            return std::upper_bound(keys.begin(),keys.end(),k)-keys.begin();
        }
    };
    std::vector<Node> nodes{Node{}};
    Id root = 0;
    struct Split { Key pivot; Id right; };
    std::optional<Split> add(Id id, Key k, Id value) {
        auto pos = nodes[id].child(k);
        if (!nodes[id].leaf) {
            auto split = add(nodes[id].links[pos],k,value);
            if (!split) return {};
            k = split->pivot;
            value = split->right;
        } else if (pos && nodes[id].keys[pos-1]==k) throw std::invalid_argument("duplicate key");
        // Reacquire the node after recursion because nodes may have grown.
        auto& n = nodes[id];
        n.keys.insert(n.keys.begin()+pos,k);
        n.links.insert(n.links.begin()+pos+!n.leaf,value);
        if (n.keys.size()<=31) return {};
        Node right;
        right.leaf = n.leaf;
        auto mid = n.keys.size()/2;
        Key pivot = n.keys[mid];
        auto cut = mid+!n.leaf;
        right.keys.assign(n.keys.begin()+cut,n.keys.end());
        right.links.assign(n.links.begin()+cut,n.links.end());
        n.keys.resize(mid);
        n.links.resize(cut);
        if (n.leaf) {
            right.next = n.next;
            n.next = nodes.size();
        }
        nodes.push_back(std::move(right));
        return Split{pivot,nodes.size()-1};
    }
public:
    void insert(Key k, Id row) {
        if (auto s=add(root,k,row)) {
            nodes.push_back({false,{s->pivot},{root,s->right}});
            root = nodes.size()-1;
        }
    }
    std::vector<Id> range(Key lo, Key hi) const {
        Id id = root;
        while (!nodes[id].leaf) id = nodes[id].links[nodes[id].child(lo)];
        std::vector<Id> result;
        do {
            auto& n = nodes[id];
            for (Id i=0;i<n.keys.size();++i) {
                if (n.keys[i]>hi) return result;
                if (n.keys[i]>=lo) result.push_back(n.links[i]);
            }
            id = n.next;
        } while (id);
        return result;
    }
};
}
