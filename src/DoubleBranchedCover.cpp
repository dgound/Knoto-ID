// Double branched cover invariant for planar knotoids.
// C++ port of double_branched_cover/two_fold_py3.py. See DoubleBranchedCover.hh.

#include "DoubleBranchedCover.hh"
#include "AnnularFrontier.hh"
#include "PolynomialInvariant.hh"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <iostream>
#include <map>
#include <limits>
#include <queue>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using std::map;
using std::pair;
using std::set;
using std::vector;

// Keep invalid topology distinct from an expired polynomial deadline.
[[noreturn]] static void dbc_error(const std::string &msg)
{
  throw DBCInputError(msg);
}

namespace {

typedef std::array<int, 4> Crossing4;            // one PD crossing: 4 arc labels
typedef vector<Crossing4> PD;                    // planar diagram
typedef pair<int, int> Corner;                   // (label, sign)
typedef vector<vector<Corner> > RegionList;      // regions, each a list of corners

const int NONE = 0;   // sentinel for a "None" Gauss label (real labels are nonzero)

void validate_gauss_code(const vector<int> &gauss, const vector<int> &signs)
{
  if (gauss.size() % 2 != 0)
    dbc_error("double_branched_cover: Gauss code must have two visits per crossing");
  const int n = (int)(gauss.size() / 2);
  if ((int)signs.size() != n)
    dbc_error("double_branched_cover: crossing-sign count does not match Gauss code");
  vector<int> positive(n + 1, 0), negative(n + 1, 0);
  for (int g : gauss)
    {
      if (g == 0 || std::abs(g) > n)
        dbc_error("double_branched_cover: Gauss labels must be 1..crossing_count");
      if (g > 0) positive[g]++;
      else negative[-g]++;
    }
  for (int c = 1; c <= n; c++)
    {
      if (positive[c] != 1 || negative[c] != 1)
        dbc_error("double_branched_cover: each crossing needs one positive and one negative visit");
      if (signs[c - 1] != 1 && signs[c - 1] != -1)
        dbc_error("double_branched_cover: crossing signs must be +1 or -1");
    }
}

//----------------------------------------------------------------------------
// Build PD from the (open) Gauss code.
PD build_pd(const vector<int> &gauss, const vector<int> &signs)
{
  validate_gauss_code(gauss, signs);
  PD pd;
  set<int> checked;
  map<int, int> pos;
  for (int i = 0; i < (int)gauss.size(); i++) pos[gauss[i]] = i;
  for (int x = 0; x < (int)gauss.size(); x++)
    {
      int g = gauss[x];
      int inv = pos[-g];
      int a = std::abs(g);
      if (checked.count(a)) continue;
      int s = signs[a - 1];
      if (g > 0 && s == 1)       pd.push_back({inv, x + 1, inv + 1, x});
      else if (g > 0 && s == -1) pd.push_back({inv, x, inv + 1, x + 1});
      else if (g < 0 && s == 1)  pd.push_back({x, inv + 1, x + 1, inv});
      else if (g < 0 && s == -1) pd.push_back({x, inv, x + 1, inv + 1});
      checked.insert(a);
    }
  return pd;
}

//----------------------------------------------------------------------------
// Build PD of the cover (arc labels taken mod m = 2*max_label, cyclic).
PD build_cover_pd(const vector<int> &gauss, const vector<int> &signs)
{
  validate_gauss_code(gauss, signs);
  PD pd;
  if (gauss.empty()) return pd;
  set<int> checked;
  int max_n = *std::max_element(gauss.begin(), gauss.end());
  int m = 2 * max_n;
  map<int, int> pos;
  for (int i = 0; i < (int)gauss.size(); i++) pos[gauss[i]] = i;
  for (int x = 0; x < (int)gauss.size(); x++)
    {
      int g = gauss[x];
      int inv = pos[-g];
      int a = std::abs(g);
      if (checked.count(a)) continue;
      int s = signs[a - 1];
      if (g > 0 && s == 1)
        pd.push_back({inv % m, (x + 1) % m, (inv + 1) % m, x % m});
      else if (g > 0 && s == -1)
        pd.push_back({inv % m, x % m, (inv + 1) % m, (x + 1) % m});
      else if (g < 0 && s == 1)
        pd.push_back({x % m, (inv + 1) % m, (x + 1) % m, inv % m});
      else if (g < 0 && s == -1)
        pd.push_back({x % m, inv % m, (x + 1) % m, (inv + 1) % m});
      checked.insert(a);
    }
  return pd;
}

//----------------------------------------------------------------------------
// Trace the regions of the diagram.
RegionList regions(const PD &pd, vector<Crossing4> *sector_regions = NULL)
{
  if (sector_regions) sector_regions->assign(pd.size(), Crossing4{{-1, -1, -1, -1}});
  set<Corner> checked;
  RegionList regionlist;
  int nb_endpoints = 0;
  map<int, vector<Corner> > occ;
  for (int j = 0; j < (int)pd.size(); j++)
    for (int l = 0; l < 4; l++)
      occ[pd[j][l]].push_back({j, l});
  for (int i = 0; i < (int)pd.size(); i++)
    for (int k = 0; k < 4; k++)
      {
        if (checked.count({i, k})) continue;
        vector<Corner> region;
        int i1 = i, k1 = k;
        while (true)
          {
            checked.insert({i1, k1});
            // The face walk enters along port k1 and leaves along port k1+1;
            // this is the sector between ports k1-1 and k1 in the crossing's
            // cyclic order. Record the face directly instead of inferring it
            // later from arc labels, which can belong to several faces.
            if (sector_regions)
              (*sector_regions)[i1][(k1 + 3) % 4] = (int)regionlist.size();
            int d = pd[i1][k1] - pd[i1][(k1 + 2) % 4];
            if (d == 1 || d < -1) region.push_back({pd[i1][k1], 1});
            else if (d == -1 || d > 1) region.push_back({pd[i1][k1], -1});

            bool found = false;
            for (const Corner &jl : occ[pd[i1][k1]])
              if (!(i1 == jl.first && k1 == jl.second))
                { i1 = jl.first; k1 = (jl.second + 1) % 4; found = true; break; }
            if (!found)
              {
                nb_endpoints++;
                if (pd[i1][k1] > pd[i1][(k1 + 2) % 4]) region.push_back({pd[i1][k1], -1});
                else region.push_back({pd[i1][k1], 1});
                if (nb_endpoints > 2)
                  dbc_error("double_branched_cover: too many endpoints");
                k1 = (k1 + 1) % 4;
              }
            if (i1 == i && k1 == k) break;
          }
        regionlist.push_back(region);
      }
  if (sector_regions)
    for (const Crossing4 &crossing : *sector_regions)
      for (int r : crossing)
        if (r < 0) dbc_error("double_branched_cover: incomplete crossing-sector region map");
  return regionlist;
}

//----------------------------------------------------------------------------
// A small undirected graph with integer edge weights (parallel edges collapsed,
// matching the networkx MultiGraph access pattern used in the reference).
struct Graph
{
  map<pair<int, int>, int> weight;   // canonical key (min,max) -> weight
  map<pair<int, int>, int> arc;      // optional arc label per edge
  set<int> nodes;

  static pair<int, int> key(int u, int v) { return u < v ? pair<int,int>(u, v) : pair<int,int>(v, u); }
  void add_node(int u) { nodes.insert(u); }
  bool has_edge(int u, int v) const { return weight.count(key(u, v)) > 0; }
  int  get_edge(int u, int v) const { return weight.at(key(u, v)); }
  void set_edge(int u, int v, int w, int a = -1)
  {
    weight[key(u, v)] = w;
    if (a != -1) arc[key(u, v)] = a;
    nodes.insert(u); nodes.insert(v);
  }
};

// Dijkstra shortest path (by summed weight); returns the node path.
vector<int> dijkstra_path(const Graph &g, int src, int dst)
{
  if (src == dst) return {src};
  map<int, int> adjbuild;
  map<int, vector<int> > adj;
  for (const auto &kv : g.weight)
    { adj[kv.first.first].push_back(kv.first.second);
      adj[kv.first.second].push_back(kv.first.first); }
  const int INF = 1 << 29;
  map<int, int> dist, prev;
  for (int n : g.nodes) dist[n] = INF;
  dist[src] = 0;
  std::priority_queue<pair<int, int>, vector<pair<int, int> >, std::greater<pair<int, int> > > pq;
  pq.push({0, src});
  while (!pq.empty())
    {
      pair<int, int> top = pq.top(); pq.pop();
      int d = top.first, u = top.second;
      if (d > dist[u]) continue;
      for (int v : adj[u])
        {
          int w = g.get_edge(u, v);
          if (dist[u] + w < dist[v])
            { dist[v] = dist[u] + w; prev[v] = u; pq.push({dist[v], v}); }
        }
    }
  if (dist.count(dst) == 0 || dist[dst] >= INF)
    dbc_error("double_branched_cover: region graph disconnected");
  vector<int> path;
  for (int at = dst; ; at = prev[at]) { path.push_back(at); if (at == src) break; }
  std::reverse(path.begin(), path.end());
  return path;
}

// summed edge weight along a shortest path (the "nesting" number)
int dijkstra_distance(const Graph &g, int src, int dst)
{
  vector<int> path = dijkstra_path(g, src, dst);
  int s = 0;
  for (int k = 0; k + 1 < (int)path.size(); k++) s += g.get_edge(path[k], path[k + 1]);
  return s;
}

//----------------------------------------------------------------------------
// The region-adjacency graph labelled by arcs (for finding cut arcs).
Graph build_arc_graph(const vector<Crossing4> &crs, const PD &pd)
{
  Graph g;
  int maxnode = 0;
  for (const Crossing4 &c : crs) for (int j = 0; j < 4; j++) maxnode = std::max(maxnode, c[j]);
  for (int n = 0; n <= maxnode; n++) g.add_node(n);
  for (int i = 0; i < (int)pd.size(); i++)
    {
      const int *r = crs[i].data();
      const int arcs[4] = {pd[i][1], pd[i][2], pd[i][3], pd[i][0]};   // arc for pair (0,1),(1,2),(2,3),(3,0)
      const int pa[4] = {0, 1, 2, 3}, pb[4] = {1, 2, 3, 0};
      for (int e = 0; e < 4; e++)
        {
          int u = r[pa[e]], v = r[pb[e]];
          if (g.has_edge(u, v)) { /* weight is 1; reference never re-adds here */ }
          else if (u != v) g.set_edge(u, v, 1, arcs[e]);
        }
    }
  return g;
}

int find_outside(const vector<int> &outer, const RegionList &regions_list)
{
  set<int> target(outer.begin(), outer.end());
  for (int i = 0; i < (int)regions_list.size(); i++)
    {
      set<int> labs;
      for (const Corner &c : regions_list[i]) labs.insert(c.first);
      if (labs == target) return i;
    }
  return -1;
}

pair<int, int> find_endpoint_regions(const vector<int> &gauss, const RegionList &regions_list)
{
  int max_cross = *std::max_element(gauss.begin(), gauss.end());
  int head = -1, tail = -1;
  for (int i = 0; i < (int)regions_list.size(); i++)
    {
      set<int> labs;
      for (const Corner &c : regions_list[i]) labs.insert(c.first);
      if (labs.count(0)) head = i;
      if (labs.count(2 * max_cross)) tail = i;
    }
  return {head, tail};
}

// arcs crossed an odd number of times on paths from the outer region to the
// two endpoint regions
vector<int> find_cut(const Graph &g, int outside, pair<int, int> end_regs)
{
  map<int, int> cnt;
  for (int target : {end_regs.first, end_regs.second})
    {
      vector<int> path = dijkstra_path(g, outside, target);
      for (int k = 0; k + 1 < (int)path.size(); k++)
        cnt[g.arc.at(Graph::key(path[k], path[k + 1]))]++;
    }
  vector<int> cuts;
  for (const auto &kv : cnt) if (kv.second % 2 == 1) cuts.push_back(kv.first);
  return cuts;
}

//----------------------------------------------------------------------------
// Build the double branched cover Gauss code. Returns (labels, flags, signs).
struct Cover { vector<int> labels; vector<int> flags; vector<int> signs; };

Cover build_cover(const vector<int> &gauss, const vector<int> &signs_in, const vector<int> &cuts)
{
  vector<int> tempgc = gauss;
  vector<int> cs = cuts;
  std::sort(cs.rbegin(), cs.rend());
  for (int cut : cs) tempgc.insert(tempgc.begin() + cut, NONE);

  vector<int> l0, l1;                       // l1: 0/1 flag, -1 = None
  bool flag = false;
  for (int t : tempgc)
    {
      if (t == NONE) { l0.push_back(NONE); l1.push_back(-1); flag = !flag; }
      else           { l0.push_back(t);    l1.push_back(flag ? 1 : 0); }
    }
  // templift = lift + reversed(lift); flags in second half are flipped
  vector<int> t0 = l0, t1 = l1;
  for (int i = (int)l0.size() - 1; i >= 0; i--) t0.push_back(l0[i]);
  for (int i = (int)l1.size() - 1; i >= 0; i--)
    { int x = l1[i]; t1.push_back(x == -1 ? -1 : (x ? 0 : 1)); }

  auto find_idx = [&](int lab, int fl) {
    for (int i = 0; i < (int)t0.size(); i++) if (t0[i] == lab && t1[i] == fl) return i;
    return -1;
  };

  Cover cover;
  set<pair<int, int> > checked;
  for (int idx = 0; idx < (int)t0.size(); idx++)
    {
      int lab = t0[idx], fl = t1[idx];
      if (lab == NONE) continue;
      pair<int, int> ck(std::abs(lab), fl);
      if (checked.count(ck)) continue;
      int start = find_idx(lab, fl);
      int end = find_idx(-lab, fl);
      checked.insert(ck);
      int none_count = 0;
      for (int k = start + 1; k < end; k++) if (t0[k] == NONE) none_count++;
      int s = signs_in[std::abs(lab) - 1];
      cover.signs.push_back(none_count % 2 == 0 ? s : -s);
    }
  for (int i = 0; i < (int)t0.size(); i++) if (t0[i] != NONE) cover.labels.push_back(t0[i]);
  for (int i = 0; i < (int)t1.size(); i++) if (t1[i] != -1)   cover.flags.push_back(t1[i]);
  return cover;
}

// Renumber cover labels into a sequential Gauss code. Returns (gauss, signs).
pair<vector<int>, vector<int> > renumber(const Cover &cover)
{
  vector<pair<int, int> > checked;
  vector<int> labels = cover.labels;
  for (int i = 0; i < (int)labels.size(); i++)
    {
      pair<int, int> ck(std::abs(labels[i]), cover.flags[i]);
      int idx = -1;
      for (int j = 0; j < (int)checked.size(); j++) if (checked[j] == ck) { idx = j; break; }
      if (idx == -1) { checked.push_back(ck); idx = (int)checked.size() - 1; }
      labels[i] = labels[i] < 0 ? -(idx + 1) : (idx + 1);
    }
  return {labels, cover.signs};
}

// Each base arc has two sides. The direction of a face walk distinguishes
// them even when several faces use the same set of unsigned arc labels.
// The lift follows the original visits and then retraces them in reverse.
// For n visits, lifted arc j on the return trip projects to arc 2*n-j
// with the opposite direction. At either endpoint (0 or n), both sides
// belong to the same base face.
pair<int,int> lifted_exterior_faces(const RegionList &cover_regions,
                                    const vector<Corner> &exterior, int n)
{
  const set<Corner> boundary(exterior.begin(), exterior.end());
  vector<int> faces;
  for (int i = 0; i < (int)cover_regions.size(); ++i)
    {
      int matches = 0;
      for (Corner side : cover_regions[i])
        {
          if (side.first > n)
            {
              side.first = 2*n - side.first;
              side.second = -side.second;
            }
          if (boundary.count(side)) ++matches;
        }
      if (matches == 0) continue;
      if (matches != (int)cover_regions[i].size())
        dbc_error("double_branched_cover: inconsistent lifted exterior incidence");
      faces.push_back(i);
    }
  if (faces.size() != 2)
    dbc_error("double_branched_cover: expected two lifts of the exterior face");
  return {faces[0], faces[1]};
}

//----------------------------------------------------------------------------
// State connectivity graph for one Kauffman state (weights 0/1/2).
Graph build_graph_2(const vector<int> &state_bits, const vector<Crossing4> &crs)
{
  Graph g;
  int node_count = 0;
  for (const Crossing4 &c : crs) for (int j = 0; j < 4; j++) node_count = std::max(node_count, c[j]);
  for (int n = 0; n <= node_count; n++) g.add_node(n);

  auto corner = [&](int u, int v) {
    if (g.has_edge(u, v)) { if (g.get_edge(u, v) > 1) g.set_edge(u, v, 1); }
    else if (u != v) g.set_edge(u, v, 1);
  };
  for (int i = 0; i < (int)state_bits.size(); i++)
    {
      int c0 = crs[i][0], c1 = crs[i][1], c2 = crs[i][2], c3 = crs[i][3];
      corner(c0, c1); corner(c1, c2); corner(c2, c3); corner(c3, c0);
      if (state_bits[i] == 0)
        {
          if (!g.has_edge(c0, c2) && c0 != c2) g.set_edge(c0, c2, 2);
          if (g.has_edge(c1, c3)) { if (g.get_edge(c1, c3) > 0) g.set_edge(c1, c3, 0); }
          else if (c1 != c3) g.set_edge(c1, c3, 0);
        }
      else
        {
          if (g.has_edge(c0, c2)) { if (g.get_edge(c0, c2) > 0) g.set_edge(c0, c2, 0); }
          else if (c0 != c2) g.set_edge(c0, c2, 0);
          if (!g.has_edge(c1, c3) && c1 != c3) g.set_edge(c1, c3, 2);
        }
    }
  return g;
}

// number of connected components of the weight-0 subgraph, minus one
int component_counter(const Graph &g)
{
  map<int, int> parent;
  for (int n : g.nodes) parent[n] = n;
  std::function<int(int)> findp = [&](int x) { while (parent[x] != x) { parent[x] = parent[parent[x]]; x = parent[x]; } return x; };
  for (const auto &kv : g.weight)
    if (kv.second == 0)
      { int a = findp(kv.first.first), b = findp(kv.first.second); if (a != b) parent[a] = b; }
  set<int> roots;
  for (int n : g.nodes) roots.insert(findp(n));
  return (int)roots.size() - 1;
}

int writhe_2(const PD &pd)
{
  int writhe = 0;
  for (const Crossing4 &x : pd)
    {
      int d = x[1] - x[3];
      if (d == 1 || d < -1) writhe += 1;
      else if (d == -1 || d > 1) writhe -= 1;
    }
  return writhe;
}

int find_region_by_labels(const vector<int> &labels, const RegionList &regions_list)
{
  vector<int> exact_matches;
  for (int i = 0; i < (int)regions_list.size(); i++)
    {
      vector<int> boundary;
      for (const Corner &c : regions_list[i]) boundary.push_back(c.first);
      if (boundary == labels) exact_matches.push_back(i);
    }
  if (exact_matches.size() == 1) return exact_matches[0];
  if (exact_matches.size() > 1)
    dbc_error("double_branched_cover: ambiguous ordered lift boundary");

  // Preserve compatibility with manually constructed DBCLift values that
  // provide only a boundary arc set, while refusing to guess if that set
  // identifies more than one face.
  set<int> target(labels.begin(), labels.end());
  int match = -1;
  for (int i = 0; i < (int)regions_list.size(); i++)
    {
      set<int> labs;
      for (const Corner &c : regions_list[i]) labs.insert(c.first);
      if (labs == target)
        {
          if (match >= 0) dbc_error("double_branched_cover: ambiguous lift boundary arc set");
          match = i;
        }
    }
  if (match >= 0) return match;
  return -1;
}

vector<int> region_boundary_labels(const RegionList &regions_list, int region)
{
  if (region < 0 || region >= (int)regions_list.size())
    dbc_error("double_branched_cover: lift boundary region index is out of range");
  vector<int> boundary;
  for (const Corner &c : regions_list[region]) boundary.push_back(c.first);
  return boundary;
}

} // anonymous namespace

//----------------------------------------------------------------------------
// Public: build the double branched cover (gc_in_st).
DBCLift double_branched_cover_lift(const vector<int> &gauss,
                                   const vector<int> &signs,
                                   const vector<int> &outer)
{
  validate_gauss_code(gauss, signs);
  if (gauss.empty())
    {
      if (outer.size() != 1 || outer[0] != 0)
        dbc_error("double_branched_cover: the trivial knotoid must have outer arc 0");
      DBCLift trivial;
      trivial.outside.push_back(0);
      trivial.inside.push_back(0);
      // The empty lift represents the annular core; two distinct face markers
      // distinguish it from an empty contractible knot in a manually built lift.
      trivial.outside_region = 0;
      trivial.inside_region = 1;
      return trivial;
    }
  if (outer.empty()) dbc_error("double_branched_cover: outer arc list is empty");
  for (int arc : outer)
    if (arc < 0 || arc > (int)gauss.size())
      dbc_error("double_branched_cover: outer arc label is out of range");

  PD pd = build_pd(gauss, signs);
  vector<Crossing4> crs_reg;
  RegionList regions_list = regions(pd, &crs_reg);
  if ((int)regions_list.size() != (int)gauss.size() / 2 + 1)
    dbc_error("double_branched_cover: Gauss diagram is not a connected planar knotoid");
  int outside_region = find_outside(outer, regions_list);
  if (outside_region < 0)
    dbc_error("double_branched_cover: outer arcs do not match any region");
  pair<int, int> end_regs = find_endpoint_regions(gauss, regions_list);
  Graph arc_graph = build_arc_graph(crs_reg, pd);
  vector<int> cuts = find_cut(arc_graph, outside_region, end_regs);
  Cover cover = build_cover(gauss, signs, cuts);
  pair<vector<int>, vector<int> > covergc = renumber(cover);
  PD coverpd = build_cover_pd(covergc.first, covergc.second);
  RegionList cover_regions = regions(coverpd);
  const auto faces = lifted_exterior_faces(cover_regions, regions_list[outside_region],
                                            static_cast<int>(gauss.size()));
  DBCLift lift;
  lift.gauss = covergc.first;
  lift.signs = covergc.second;
  lift.outside_region = faces.first;
  lift.inside_region = faces.second;
  for (const Corner &c : cover_regions[faces.first]) lift.outside.push_back(c.first);
  for (const Corner &c : cover_regions[faces.second]) lift.inside.push_back(c.first);
  return lift;
}

//----------------------------------------------------------------------------
namespace {
// Revalidate both ordered boundary walks for every lift. The ordinary
// evaluator and the resumable retry path use identical face assignments.
struct LiftGeometry {
  PD pd;
  vector<Crossing4> crs_reg;
  int writhe,outside_region,inside_region;

  explicit LiftGeometry(const DBCLift& lift) {
    pd = build_cover_pd(lift.gauss, lift.signs);
    RegionList regions_list = regions(pd, &crs_reg);
    if ((int)regions_list.size() != (int)pd.size() + 2)
      dbc_error("double_branched_cover: lift is not a connected planar knot diagram");
    writhe = writhe_2(pd);
    outside_region = lift.outside_region;
    inside_region = lift.inside_region;
    if (outside_region < -1 || outside_region >= (int)regions_list.size() ||
        inside_region < -1 || inside_region >= (int)regions_list.size())
      dbc_error("double_branched_cover: lift boundary region index is out of range");
    if (outside_region < 0) outside_region = find_region_by_labels(lift.outside, regions_list);
    if (inside_region < 0) inside_region = find_region_by_labels(lift.inside, regions_list);
    if (outside_region < 0 || inside_region < 0)
      dbc_error("double_branched_cover: lift boundary region not found");
    if (region_boundary_labels(regions_list, outside_region) != lift.outside ||
        region_boundary_labels(regions_list, inside_region) != lift.inside)
      dbc_error("double_branched_cover: lift boundary labels disagree with explicit region IDs");
  }

  vector<Crossing> crossings() const {
    vector<Crossing> frontier_crossings;
    frontier_crossings.reserve(pd.size());
    for (std::size_t i = 0; i < pd.size(); ++i)
      {
        Crossing crossing(pd[i][0], pd[i][1], pd[i][2], pd[i][3]);
        crossing.set_region(0, 1, crs_reg[i][0]);
        crossing.set_region(1, 2, crs_reg[i][1]);
        crossing.set_region(2, 3, crs_reg[i][2]);
        crossing.set_region(3, 0, crs_reg[i][3]);
        frontier_crossings.push_back(crossing);
      }
    return frontier_crossings;
  }
};
}

// Jones polynomial of a knot in a solid torus (jones_poly_st).
static Polynomial evaluate_lift(const DBCLift &lift,time_t timeout,const std::string &method,
                                RecursiveStatistics* statistics,FrontierRecovery recovery,
                                const PolynomialDeadline& deadline)
{
  if(deadline.expired()) throw std::runtime_error("DoubleBranchedCover: Timeout.");
  if(statistics) *statistics=RecursiveStatistics();
  const vector<std::string> vars = {"A", "v"};
  if (method != "default" && method != "simple" && method != "recursive" &&
      method != "frontier" && method != "auto" && method != "recursive-simplify")
    throw std::invalid_argument("Unknown double-branched-cover Jones method: " + method);
  if (lift.gauss.empty())
    {
      if (!lift.signs.empty())
        dbc_error("double_branched_cover: empty lift has crossing signs");
      if (lift.outside_region < 0 || lift.inside_region < 0)
        dbc_error("double_branched_cover: empty lift requires explicit boundary markers");
      const long v_exponent = lift.outside_region == lift.inside_region ? 0 : 1;
      return Polynomial::from_integer_laurent(IntegerLaurent(1), vars, {0, v_exponent});
    }
  const LiftGeometry geometry(lift);
  const auto& crs_reg=geometry.crs_reg;
  const int outside_region=geometry.outside_region,inside_region=geometry.inside_region;
  const int writhe=geometry.writhe;
  int n=static_cast<int>(crs_reg.size());

  if (method == "frontier" || method == "auto" || method == "recursive-simplify")
    {
      try
        {
          const auto frontier_crossings=geometry.crossings();
          if(method=="recursive-simplify")
            return PolynomialInvariant::annular_polynomial_recursive(frontier_crossings,writhe,
              outside_region,inside_region,timeout,statistics);
          const std::set<int> marked_arcs = frontier_marked_arcs(
              frontier_crossings, outside_region, inside_region);
          FrontierStatistics statistics;
          constexpr std::size_t states=65536, slots=4194304;
          try
            {
              auto terms=decorated_frontier<annular_detail::compact>(frontier_crossings,true,false,marked_arcs,
                                            states,slots,deadline,statistics);
              auto result=assemble_decorated_frontier(terms,vars,true,true,false,writhe);
              if(deadline.expired()) throw std::runtime_error("DoubleBranchedCover: Timeout.");
              return result;
            }
          catch(const FrontierLimit&)
            {
              if(!recovery) throw;
              // Use exactly the same lifted crossing order and marked faces.
              auto terms=recovery(frontier_crossings,true,false,marked_arcs,states,slots,deadline);
              auto result=assemble_decorated_frontier(terms,vars,true,true,false,writhe);
              if(deadline.expired()) throw std::runtime_error("DoubleBranchedCover: Timeout.");
              return result;
            }
        }
      catch (const FrontierLimit &)
        {
          if (method == "frontier") throw;
          // auto mode falls back to the exact same exhaustive state sum below.
        }
    }

  // loop factor (-A^2 - A^-2)
  Polynomial loop(vars);
  loop.add(-1.0, "A", 2);
  loop.add(-1.0, "A", -2);

  Polynomial total(vars);
  if (n >= std::numeric_limits<unsigned long>::digits)
    throw std::length_error("DoubleBranchedCover: exhaustive state count exceeds machine mask width");
  const unsigned long state_count = 1UL << n;
  for (unsigned long mask = 0; mask < state_count; mask++)
    {
      if (deadline.expired())
        throw std::runtime_error("DoubleBranchedCover: Timeout.");
      vector<int> bits(n);
      int ones = 0;
      for (int i = 0; i < n; i++) { bits[i] = (mask >> i) & 1UL; ones += bits[i]; }
      int a_exp = (n - ones) - ones;   // A^(#0 - #1)

      Graph g = build_graph_2(bits, crs_reg);
      int comp = component_counter(g);
      int nest = (outside_region == inside_region) ? 0
                 : dijkstra_distance(g, outside_region, inside_region);
      int delta = (nest != 0) ? (comp - nest) : (comp - 1);
      if (delta < 0)
        dbc_error("double_branched_cover: negative loop exponent");

      // term = A^a_exp * loop^delta * v^nest
      Polynomial term(vars);
      term.add(1.0, "A", a_exp);
      for (int d = 0; d < delta; d++) term.multiply(loop);
      if (nest != 0) { Polynomial vpow(vars); vpow.add(1.0, "v", nest); term.multiply(vpow); }
      total.add(term);
    }

  // multiply by (-A^3)^(-writhe) = (-1)^writhe * A^(-3*writhe)
  Polynomial norm(vars);
  norm.add(writhe % 2 == 0 ? 1.0 : -1.0, "A", -3 * writhe);
  total.multiply(norm);
  return total;
}

//----------------------------------------------------------------------------
Polynomial solid_torus_jones_polynomial(const DBCLift& lift,time_t timeout,
    const std::string& method,RecursiveStatistics* statistics)
{ return evaluate_lift(lift,timeout,method,statistics,nullptr,PolynomialDeadline(timeout)); }

Polynomial double_branched_cover_polynomial(const vector<int> &gauss,
                                            const vector<int> &signs,
                                            const vector<int> &outer,
                                            time_t timeout,
                                            const std::string &method)
{
  return solid_torus_jones_polynomial(double_branched_cover_lift(gauss, signs, outer),
                                      timeout, method);
}

//----------------------------------------------------------------------------
// Public: full invariant from a KnotoID planar PlanarDiagram. Extracts the
// extended oriented Gauss code (crossings + signs + exterior arcs) produced by
// PlanarDiagram::save_to_file_extended_gauss_code and feeds it to the raw
// Gauss-code implementation. Arcs are numbered in traversal order by that
// writer, matching the position-based arc labels this invariant expects.
static std::string diagram_code(PlanarDiagram &diagram)
{
  if (!diagram.is_planar() || diagram.is_cyclic())
    dbc_error("DBC requires an open planar knotoid");
  // The diagram writer emits "empty_diagram" for a crossing-free arc. Its
  // lift is the essential core of the solid torus (v), not the S^3 unknot (1).
  if(diagram.get_nb_crossings(true)==0) return "empty_diagram";
  std::ostringstream oss;
  diagram.save_to_file_extended_gauss_code(oss,true);
  return oss.str();
}

static DBCLift lift_code(const std::string& code)
{
  if(code=="empty_diagram")
    return double_branched_cover_lift(vector<int>(),vector<int>(),vector<int>(1,0));

  vector<int> gauss, signs, outer;
  bool signs_seen = false;
  std::istringstream iss(code);
  std::string tok;
  while (iss >> tok)
    {
      bool has_digit = tok.find_first_of("0123456789") != std::string::npos;
      if (!has_digit)                       // token of only +/- => the sign string
        {
          for (char c : tok) signs.push_back(c == '+' ? 1 : -1);
          signs_seen = true;
        }
      else if (!signs_seen)
        gauss.push_back(std::stoi(tok));    // signed crossing sequence
      else
        outer.push_back(std::stoi(tok));    // exterior arc labels
    }

  if (gauss.empty())
    dbc_error("double_branched_cover: empty or non-knotoid diagram");
  if (signs.empty())
    dbc_error("double_branched_cover: could not read crossing signs");
  return double_branched_cover_lift(gauss, signs, outer);
}

Polynomial double_branched_cover_polynomial(PlanarDiagram &diagram, time_t timeout,
                                            const std::string &method)
{ return solid_torus_jones_polynomial(lift_code(diagram_code(diagram)),timeout,method); }

Polynomial double_branched_cover_polynomial(PlanarDiagram &diagram,time_t timeout,
    const std::string &method,RecursiveStatistics* statistics)
{ return solid_torus_jones_polynomial(lift_code(diagram_code(diagram)),timeout,method,statistics); }

static FrontierComplexity lift_complexity(const DBCLift& lift)
{
  const PD pd=build_cover_pd(lift.gauss,lift.signs);
  vector<Crossing> crossings;
  crossings.reserve(pd.size());
  for(const Crossing4& c:pd) crossings.emplace_back(c[0],c[1],c[2],c[3]);
  return frontier_complexity(crossings,true);
}

FrontierComplexity double_branched_cover_frontier_complexity(PlanarDiagram& diagram)
{ return lift_complexity(lift_code(diagram_code(diagram))); }

PassMoveSelection DBCPassEvaluation::prepare(PlanarDiagram& diagram,long moves,long unsuccessful)
{
  scored.clear();
  auto score=[this](PlanarDiagram& candidate) {
    const auto code=diagram_code(candidate);
    auto found=scored.find(code);
    if(found!=scored.end()) return found->second.cost;
    auto lift=lift_code(code);
    const auto cost=lift_complexity(lift);
    scored.emplace(code,Entry{std::move(lift),cost});
    return cost;
  };
  return simplify_with_frontier_selection(diagram,moves,unsuccessful,score,&alternatives,&seeds);
}

Polynomial DBCPassEvaluation::evaluate(PlanarDiagram& diagram,time_t timeout,
    const std::string& method,FrontierRecovery recovery) const
{
  // Revalidate the domain and match the entire oriented code, including
  // signs and exterior arcs. The caller can edit the diagram after prepare.
  const PolynomialDeadline limit(timeout);
  const auto code=diagram_code(diagram);
  const auto found=scored.find(code);
  if(found==scored.end())
    return evaluate_lift(lift_code(code),timeout,method,nullptr,recovery,limit);
  const auto& primary=found->second.lift;
  if((method!="frontier" && method!="auto") || (!seeds.ready && alternatives.empty()))
    return evaluate_lift(primary,timeout,method,nullptr,recovery,limit);

  // Start with the chosen marked lift. Only a storage failure justifies
  // more work. The exhaustive fallback, if requested, runs once at the end.
  try { return evaluate_lift(primary,timeout,"frontier",nullptr,recovery,limit); }
  catch(const FrontierLimit&) {}
  auto candidates=alternatives;
  seeds.expand(candidates,limit);
  std::set<std::string> seen{code};
  std::map<std::string,Entry> extra;
  std::vector<std::pair<const Entry*,size_t>> queue;
  for(size_t i=0;i<candidates.size();++i) {
    if(limit.expired()) throw std::runtime_error("DoubleBranchedCover: Timeout.");
    auto key=diagram_code(candidates[i]);
    if(!seen.insert(key).second) continue;
    auto cached=scored.find(key);
    if(cached!=scored.end()) queue.emplace_back(&cached->second,i);
    else {
      // Simplification acts only on the planar knotoid. Recompute both
      // annular markers from this candidate, never transfer face numbers.
      auto lift=lift_code(key);
      auto cost=lift_complexity(lift);
      auto item=extra.emplace(key,Entry{std::move(lift),cost});
      queue.emplace_back(&item.first->second,i);
    }
  }
  std::stable_sort(queue.begin(),queue.end(),[](const std::pair<const Entry*,size_t>& a,
                                                const std::pair<const Entry*,size_t>& b) {
    return a.first->cost.log_work<b.first->cost.log_work;
  });
  vector<annular_detail::Input> inputs;
  auto append=[&](const DBCLift& lift,size_t index,bool tried) {
    if(limit.expired()) throw std::runtime_error("DoubleBranchedCover: Timeout.");
    const LiftGeometry geometry(lift);
    auto crossings=geometry.crossings();
    auto marked=frontier_marked_arcs(crossings,geometry.outside_region,geometry.inside_region);
    inputs.push_back({std::move(crossings),std::move(marked),geometry.writhe,
                      index,tried,&lift.gauss});
  };
  for(const auto& choice:queue) {
    const auto& lift=choice.first->lift;
    if(lift.gauss.empty()) {
      auto result=evaluate_lift(lift,timeout,"frontier",nullptr,nullptr,limit);
      diagram=candidates[choice.second];
      return result;
    }
    append(lift,choice.second,false);
  }
  if(annular_detail::more_orders) append(primary,candidates.size(),true);
  size_t winner=candidates.size();
  Polynomial result;
  if(annular_detail::retry(inputs,limit,result,winner)) {
    if(winner<candidates.size()) diagram=candidates[winner];
    return result;
  }
  if(method=="frontier") throw FrontierLimit("All marked lifts exceeded frontier limits");
  return evaluate_lift(primary,timeout,"default",nullptr,nullptr,limit);
}
