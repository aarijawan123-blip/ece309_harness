#include "skills/dep_graph.h"

#include <algorithm>
#include <unordered_set>
#include <utility>

bool DepGraph::add_node(const std::string& name) {
    return requires_.emplace(name, std::vector<std::string>{}).second;
}

bool DepGraph::add_edge(const std::string& from, const std::string& to) {
    auto it = requires_.find(from);
    if (it == requires_.end()) return false;
    auto& edges = it->second;
    if (std::find(edges.begin(), edges.end(), to) != edges.end()) return false;
    edges.push_back(to);
    required_by_[to].push_back(from);
    return true;
}

bool DepGraph::has_node(const std::string& name) const {
    return requires_.find(name) != requires_.end();
}

std::size_t DepGraph::node_count() const noexcept {
    return requires_.size();
}

const std::vector<std::string>& DepGraph::requirements(const std::string& name) const {
    static const std::vector<std::string> empty;
    auto it = requires_.find(name);
    return it == requires_.end() ? empty : it->second;
}

bool DepGraph::dfs(const std::string& node,
                   std::unordered_map<std::string, int>& color,
                   std::vector<std::string>& path, std::vector<std::string>* out,
                   std::string* error) const {
    // 0 = unvisited, 1 = on the current path, 2 = finished.
    color[node] = 1;
    path.push_back(node);
    for (const auto& next : requirements(node)) {
        if (!has_node(next)) {
            *error = "missing: " + next + " (required by " + node + ")";
            return false;
        }
        if (color[next] == 1) {
            *error = "cycle: ";
            auto start = std::find(path.begin(), path.end(), next);
            for (auto it = start; it != path.end(); ++it)
                *error += *it + " -> ";
            *error += next;
            return false;
        }
        if (color[next] == 0 && !dfs(next, color, path, out, error))
            return false;
    }
    path.pop_back();
    color[node] = 2;
    out->push_back(node);
    return true;
}

bool DepGraph::order_from(const std::string& root, std::vector<std::string>* out,
                          std::string* error) const {
    if (!has_node(root)) {
        *error = "unknown: " + root;
        return false;
    }
    out->clear();
    std::unordered_map<std::string, int> color;
    std::vector<std::string> path;
    return dfs(root, color, path, out, error);
}

std::vector<std::string> DepGraph::dependents(const std::string& name) const {
    std::unordered_set<std::string> seen{name};
    std::vector<std::string> level{name}, result;
    while (!level.empty()) {
        std::vector<std::string> next_level;
        for (const auto& node : level) {
            auto it = required_by_.find(node);
            if (it == required_by_.end()) continue;
            for (const auto& dependent : it->second)
                if (seen.insert(dependent).second) next_level.push_back(dependent);
        }
        // Each level has the same distance from the starting skill.
        std::sort(next_level.begin(), next_level.end());
        result.insert(result.end(), next_level.begin(), next_level.end());
        level = std::move(next_level);
    }
    return result;
}
