#include "PolynomialInvariant.hh"
#include "DecoratedFrontier.hh"
#include "TreeFrontier.hh"
#include "PlanarFrontier.hh"
#include "Polygon.hh"
#include "Random.hh"
#include <random>
#include <cstdlib>

namespace {
int comparisons=0;
std::string context;
void require(bool condition,const char* message)
{ if(!condition) throw std::runtime_error(message); }
void equal(const Polynomial& a,const Polynomial& b,const char* context)
{
  ++comparisons;
  if(!(a==b))
    { std::cerr<<context<<"\nLeft:"<<a<<"\nRight:"<<b<<"\n"; throw std::runtime_error("Polynomial mismatch"); }
}

void check_diagram(PlanarDiagram diagram,bool planar,bool arrow,bool cyclic)
{
  PolynomialInvariant engine(diagram,planar,arrow);
  const char* test_timeout=std::getenv("KNOTOID_TEST_TIMEOUT");
  engine.set_timeout(test_timeout ? std::max(1,std::atoi(test_timeout)) : 10);
  Polynomial reference=engine.get_polynomial_recursive("legacy",true);
  equal(reference,engine.get_polynomial_recursive("default",true),"Cached regions");
  equal(reference,engine.get_polynomial_recursive("verify",true),"Verified regions/statistics/boundaries");
  equal(reference,engine.get_polynomial_recursive("arc_order",true),"Alternative crossing order");
  equal(reference,engine.get_polynomial_recursive("recursive-simplify",true),"Exact simplifying recursion");
  equal(reference,engine.get_polynomial_recursive("auto",true),"Automatic engine");
  equal(reference,engine.get_polynomial_recursive("frontier",true),"Frontier bracket");
  equal(reference,engine.get_polynomial_recursive("verify",true),"Reuse after frontier evaluation");
  if(diagram.get_nb_crossings(true)>=2)
    {
      const PolynomialDeadline deadline(engine.get_timeout());
      diagram.create_regions();
      const auto cr=diagram.get_crossings();
      int head=-1;
      for(const auto& c:cr) if(c.arc0>0 && c.arc1<0) head=c.region01;
      const auto marks=planar ? frontier_marked_arcs(cr,1,head) : std::set<int>{};
      tree_frontier::Evaluator tree(cr,cyclic,arrow,marks,deadline);
      const auto terms=tree.run();
      require(tree.joins>0,"Expected a binary tree join");
      const auto vars=reference.get_variable_names();
      equal(reference,assemble_decorated_frontier(terms,vars,cyclic,planar,arrow,diagram.get_writhe()),
            "Tree recovery");
    }
  if(!arrow&&diagram.get_nb_crossings(true)<=12)
    equal(reference,engine.get_polynomial_simple(),"Independent exhaustive smoothing");
  diagram.simplify();
  PolynomialInvariant simplified(diagram,planar,arrow);
  equal(reference,simplified.get_polynomial_recursive("auto",true),"Reidemeister I/II invariance");
}

int encode_word(const std::vector<int>& word)
{
  if(word.empty()) return 0;
  for(std::size_t i=1;i<word.size();++i)
    require(word[i]!=word[i-1],"Reference cusp word is not reduced");
  return word[0]*static_cast<int>(word.size());
}

std::vector<int> reduce_word(const std::vector<int>& word)
{
  std::vector<int> result;
  for(std::size_t i=0;i<word.size();++i)
    {
      require(word[i]==-1||word[i]==1,"Cusp letters must be signed units");
      if(!result.empty()&&result.back()==word[i]) result.pop_back();
      else result.push_back(word[i]);
    }
  return result;
}

std::vector<int> decode_word(int word)
{
  std::vector<int> result;
  const int sign=word<0 ? -1 : 1;
  const int length=word<0 ? -word : word;
  for(int i=0;i<length;++i) result.push_back((i&1) ? -sign : sign);
  return result;
}

void check_cusp_word_algebra()
{
  using decorated_frontier_detail::concatenate_words;
  using decorated_frontier_detail::reverse_word;
  require(concatenate_words(1,1)==0,"Equal adjacent cusp letters did not cancel");
  require(concatenate_words(2,-1)==1,"Cusp cancellation did not propagate through an alternating word");
  require(reverse_word(2)==2&&reverse_word(3)==-3&&reverse_word(-4)==-4,
          "Signed cusp word reversal is incorrect");

  std::mt19937 random(910237);
  std::uniform_int_distribution<int> length(0,40),letter(0,1);
  for(int trial=0;trial<5000;++trial)
    {
      std::vector<int> left(length(random)),right(length(random));
      for(std::size_t i=0;i<left.size();++i) left[i]=letter(random) ? 1 : -1;
      for(std::size_t i=0;i<right.size();++i) right[i]=letter(random) ? 1 : -1;
      const std::vector<int> reduced_left=reduce_word(left);
      const std::vector<int> reduced_right=reduce_word(right);
      std::vector<int> joined=reduced_left;
      joined.insert(joined.end(),reduced_right.begin(),reduced_right.end());
      require(concatenate_words(encode_word(reduced_left),encode_word(reduced_right))==
              encode_word(reduce_word(joined)),"Encoded cusp concatenation differs from stack reduction");

      std::vector<int> reversed;
      for(std::vector<int>::const_reverse_iterator it=reduced_left.rbegin();it!=reduced_left.rend();++it)
        reversed.push_back(-*it);
      require(decode_word(reverse_word(encode_word(reduced_left)))==reversed,
              "Encoded cusp reversal differs from reverse-and-flip");
    }
}

void check_local_pairings()
{
  using namespace decorated_frontier_detail;
  // Join two exposed ends via an internal path. Trace the signed cusp
  // letters explicitly, including reversal, independently of the splice.
  for(int w=-3;w<=3;++w) for(int first:{-1,0,1}) for(int second:{-1,0,1})
    for(int mask=0;mask<8;++mask)
      {
        const int a=mask&1,b=(mask>>1)&1,c=(mask>>2)&1;
        Ports ports={{{4,1,a},{2,w,b},{1,reverse_word(w),b},{5,2,c}}};
        Key key(4,-1);
        int ordinary=0,essential=0;
        smooth(ports,key,0,1,first,ordinary,essential);
        smooth(ports,key,2,3,second,ordinary,essential);
        std::vector<int> path={-1};
        if(first) path.push_back(first);
        for(int letter:decode_word(w)) path.push_back(letter);
        if(second) path.push_back(second);
        path.insert(path.end(),{1,-1});
        const int word=encode_word(reduce_word(path)),parity=a^b^c;
        require(key==Key{2+parity,word,parity,reverse_word(word)} &&
                !ordinary && !essential,"Local path splice changed cusp word or parity");

        // Same four ports, entirely internal. The two smoothings yield
        // either two circles or one joined circle with XOR parity.
        Ports loops={{{1,0,a},{0,0,a},{3,0,b},{2,0,b}}};
        Ports joined=loops;
        smooth(loops,key,0,1,first,ordinary,essential);
        smooth(loops,key,2,3,second,ordinary,essential);
        require(essential==a+b && ordinary==2-a-b,"Separate circle parity");
        ordinary=essential=0;
        smooth(joined,key,0,3,first,ordinary,essential);
        smooth(joined,key,1,2,second,ordinary,essential);
        require(essential==(a^b) && ordinary==1-essential,"Joined circle parity");
      }
}

void check_winding_terms()
{
  using namespace decorated_frontier_detail;
  WindingTerms row;
  require(row.empty() && row.begin()==row.end(),"Nonempty initial winding row");
  row.emplace_back(2,Laurent(7));
  row.find_or_insert(4)->second=Laurent(-3);
  row.find_or_insert(0)->second=Laurent(1);
  require(row.end()-row.begin()==3 && row.begin()[0].first==0 &&
          row.begin()[1].first==2 && row.begin()[2].first==4,"Unsorted winding spill");
  auto* middle=row.find_or_insert(2);
  middle->second.add_shifted(Laurent(-7),0);
  require(middle->second.empty(),"Winding promotion lost a coefficient");
  row.erase(middle);
  row.erase(row.find_or_insert(0));
  require(row.end()-row.begin()==1 && row.front().first==4 &&
          row.front().second.dense().coefficients.at(0)==-3,"Lost surviving winding");
  row.erase(row.begin());
  require(row.empty() && row.find_or_insert(0)->second.empty(),"Reused cancelled coefficient");
  row.find_or_insert(0)->second=Laurent(1);
  row.find_or_insert(1)->second=Laurent(2);
  row.clear();
  require(row.empty() && row.find_or_insert(1)->second.empty(),"Reused spilled coefficient");
}

template<class BoundaryKey>
void check_state_index()
{
  using namespace decorated_frontier_detail;
  StateLayer<BoundaryKey> layer;
  LayerIndex<BoundaryKey> index;
  // Force every key into the same bucket, varying partners, marked parity
  // and signed cusp words independently. Cross several storage blocks.
  index.reset(layer,4,1);
  std::vector<BoundaryKey> keys;
  for(int i=0;i<200;++i)
    {
      const Key fields={2+i%2,i/2-50,i%2,reverse_word(i/2-50)};
      keys.emplace_back(fields.begin(),fields.end());
      const auto row=index.find_or_insert(layer,keys.back());
      require(row==std::size_t(i),"Distinct decorated keys merged");
      layer.terms[row].emplace_back(i,Laurent(1));
    }
  for(int i:{199,63,0})
    {
      layer.terms[i].clear();
      index.erase_empty(keys[i],i);
    }
  for(int i:{0,63,199})
    {
      keys[i][1]+=500;
      keys[i][3]=reverse_word(keys[i][1]);
      const auto row=index.find_or_insert(layer,keys[i]);
      require(row==std::size_t(i) && layer.terms[row].empty(),"Cancelled row not reused");
      layer.terms[row].emplace_back(i,Laurent(-1));
    }
  for(std::size_t i=0;i<keys.size();++i)
    {
      const auto row=index.find_or_insert(layer,keys[i]);
      require(row==i && layer.terms[row].front().first==int(i),"Collision chain lost a state");
    }
  index.reset(layer,0,0);
  require(index.find_or_insert(layer,{})==0 && index.find_or_insert(layer,{})==0 &&
          layer.terms.size()==1,"Empty cyclic key did not merge");
  index.reset(layer,8,2);
  const BoundaryKey wider={2,1,0,-1,6,0,4,0};
  require(index.find_or_insert(layer,wider)==0 &&
          std::equal(wider.begin(),wider.end(),layer.key(0)),"Layer retained a stale key width");
}

void check_local_loop_merge()
{
  using namespace decorated_frontier_detail;
  // Start with the middle curl, away from both terminals. The local
  // loop makes the two outputs coincide even though no old arc enters.
  const std::vector<Crossing> cr={Crossing(0),Crossing(0,1,1,2),Crossing(2,3,3,4),
                                  Crossing(4,5,5,6),Crossing(6)};
  const PolynomialDeadline deadline(10);
  PackedSweep sweep(cr,false,deadline);
  sweep.ordered=true;
  sweep.remaining={1,3,2};
  FrontierStatistics stats;
  require(!sweep.advance(cr,false,{},1,16,deadline,stats,2),"Expected to pause after one curl");
  require(stats.transitions==2 && sweep.current_states==1 && sweep.current_coefficients==1,
          "Local loop was incorrectly treated as two unique outputs");
  const auto sum=sweep.states.terms[0].front().second.dense();
  require(sum.offset==-1 && sum.coefficients.size()==1 && sum.coefficients[0]==-1,
          "Incorrect cancellation at an isolated curl");
}

void check_separator_retry(const std::string& root)
{
  using namespace decorated_frontier_detail;
  const auto saved=random_generator;
  for(bool cyclic:{false,true})
    {
      random_generator.seed(1);
      Polygon polygon(root+"/pass_runtime_inputs/curve-32-2.xyz",cyclic,false);
      polygon.set_closure(.23,.47,1,cyclic?"rays":"open");
      polygon.simplify_polygon(.23,.47,1);
      auto diagram=polygon.get_planar_diagram(.23,.47,1,!cyclic);
      diagram.create_regions();
      const auto cr=diagram.get_crossings();
      int head=-1;
      for(const auto& c:cr) if(c.arc0>0 && c.arc1<0) head=c.region01;
      const auto marked=cyclic ? std::set<int>{0} : frontier_marked_arcs(cr,1,head);
      const PolynomialDeadline limit(30);
      Sweep reference(cr,cyclic,limit);
      auto ids=reference.remaining;
      const PolynomialDeadline expired(1,PolynomialDeadline::Clock::now()-std::chrono::seconds(2));
      bool stopped=false;
      try { separator_order(cr,ids,expired); }
      catch(const std::runtime_error& e) { stopped=std::string(e.what()).find("Timeout.")!=std::string::npos; }
      require(stopped,"Separator search restarted the deadline");
      stopped=false;
      try { tree_frontier::Evaluator(cr,cyclic,!cyclic,marked,expired).run(); }
      catch(const std::runtime_error& e) { stopped=std::string(e.what()).find("Timeout.")!=std::string::npos; }
      require(stopped,"Tree restarted the deadline");
      bool exhausted=false;
      try { tree_frontier::Evaluator(cr,cyclic,!cyclic,marked,limit).run({1,1}); }
      catch(const FrontierLimit&) { exhausted=true; }
      require(exhausted,"Tree ignored the storage limit");
      auto order=separator_order(cr,ids,limit).remaining;
      require(order!=ids && order==separator_order(cr,ids,limit).remaining,"Expected reproducible alternate order");
      Sweep wider(cr,cyclic,limit);
      require(wider.use_separator_order(cr,limit,128),"Missing wider separator plan");
      const auto wide_order=wider.remaining;
      Sweep duplicate(cr,cyclic,limit);
      require(!duplicate.use_separator_order(cr,limit,128,&wide_order) && duplicate.remaining==ids,
              "Repeated a previously exhausted permutation");
      stopped=false;
      try { duplicate.use_separator_order(cr,expired,128); }
      catch(const std::runtime_error& e) { stopped=std::string(e.what()).find("Timeout.")!=std::string::npos; }
      require(stopped,"Wider separator search restarted the deadline");
      std::sort(ids.begin(),ids.end());
      std::sort(order.begin(),order.end());
      require(ids==order,"Separator search lost a crossing");
      FrontierStatistics a,b;
      reference.advance(cr,!cyclic,marked,65536,4194304,limit,a,std::numeric_limits<std::size_t>::max());
      const auto expected=reference.finish(cyclic);
      FrontierStatistics c;
      wider.advance(cr,!cyclic,marked,65536,4194304,limit,c,std::numeric_limits<std::size_t>::max());
      const auto wide_result=wider.finish(cyclic);
      require(wide_result.size()==expected.size(),"Wide search changed polynomial support");
      for(const auto& term:expected)
        {
          const auto& other=wide_result.at(term.first);
          require(other.offset==term.second.offset && other.coefficients==term.second.coefficients,
                  "Wide search changed an exact coefficient");
        }
      require(a.peak_states>4000,"Fixture no longer exercises a retry");
      const auto actual=decorated_frontier(cr,cyclic,!cyclic,marked,4000,4194304,limit,b);
      require(!expected.empty() && actual.size()==expected.size(),"Retry changed polynomial support");
      for(const auto& term:expected)
        {
          const auto& other=actual.at(term.first);
          require(other.offset==term.second.offset && other.coefficients==term.second.coefficients,
                  "Retry changed an exact coefficient");
        }
      bool limited=false;
      try { decorated_frontier(cr,cyclic,!cyclic,marked,1,4194304,limit,b); }
      catch(const FrontierLimit&) { limited=true; }
      require(limited,"Retry exceeded the state limit");
    }
  random_generator=saved;
}

void check_key_width_boundary()
{
  using namespace decorated_frontier_detail;
  // A chain of curls keeps these long sweeps small on both sides of the
  // dispatch threshold. Compare with the full-width sweep directly.
  for(int n:{256,257,1024,1025})
    {
      std::vector<Crossing> cr={Crossing(0)};
      for(int i=0;i<n;++i) cr.emplace_back(2*i,2*i+1,2*i+1,2*i+2);
      cr.emplace_back(2*n);
      const PolynomialDeadline limit(10);
      FrontierStatistics a,b;
      Sweep wide(cr,false,limit);
      require(wide.advance(cr,true,{},65536,4194304,limit,a,std::numeric_limits<std::size_t>::max()),
              "Incomplete full-width reference sweep");
      const auto reference=wide.finish(false);
      const auto actual=decorated_frontier(cr,false,true,{},65536,4194304,limit,b);
      require(!reference.empty() && actual.size()==reference.size() && a.transitions==b.transitions,
              "Frontier dispatch changed support or transition count");
      for(const auto& term:reference)
        {
          const auto& other=actual.at(term.first);
          require(other.offset==term.second.offset && other.coefficients==term.second.coefficients,
                  "Frontier dispatch changed coefficients");
        }
    }
  StateLayer<PackedKey> layer;
  LayerIndex<PackedKey> index;
  index.reset(layer,6,1);
  const PackedKey a={1029,-512,0,0,3,512},b={1029,-512,0,0,3,-512};
  require(index.find_or_insert(layer,a)==0 && index.find_or_insert(layer,b)==1 &&
          index.find_or_insert(layer,a)==0,"Packed key lost its last signed word");
}

void check_decorated_arithmetic()
{
  using decorated_frontier_detail::Laurent;
  auto check=[](const Laurent& actual,const IntegerLaurent& expected) {
    const auto dense=actual.dense();
    require(dense.offset==expected.offset && dense.coefficients==expected.coefficients,
            "Decorated coefficients differ from dense arbitrary precision");
  };
  // Grow a coefficient buffer, cancel the low terms, then reuse the
  // spare capacity with overlapping left shifts and zero-filled gaps.
  Laurent growing(1);
  IntegerLaurent dense_growing(1);
  for(int shift:{-20,0,-6,-10,-2})
    {
      growing.add_shifted(Laurent(1),shift);
      dense_growing.add_shifted(IntegerLaurent(1),shift);
      if(shift==-20)
        {
          growing.add_shifted(Laurent(-1),shift);
          dense_growing.add_shifted(IntegerLaurent(-1),shift);
        }
      check(growing,dense_growing);
    }
  Laurent compact(1);
  IntegerLaurent reference(1);
  compact.add_shifted(Laurent(-2),-4);
  reference.add_shifted(IntegerLaurent(-2),-4);
  compact.multiply_delta();
  reference.multiply_delta(1);
  check(compact,reference);
  require(compact.size()==4,"Expected every other coefficient to be stored");
  compact.add_shifted(Laurent(3),0);
  reference.add_shifted(IntegerLaurent(3),0);
  require(compact.size()==7,"Mixed parity did not widen the stride");
  check(compact,reference);
  // A dense source, a compressed source and negative offsets in one sum.
  Laurent sum(-1);
  IntegerLaurent expected(-1);
  sum.add_shifted(compact,-3);
  expected.add_shifted(reference,-3);
  for(int i=0;i<110;++i)
    {
      sum.multiply_delta();
      expected.multiply_delta(1);
      sum.add_shifted(Laurent(i%5-2),i%13-6);
      expected.add_shifted(IntegerLaurent(i%5-2),i%13-6);
      check(sum,expected);
    }
  for(int sign:{-1,1})
    {
      Laurent value(sign);
      IntegerLaurent big(sign);
      for(int i=0;i<100;++i)
        {
          value.add_shifted(value,0);
          big.add_shifted(big,0);
          check(value,big);
        }
      Laurent copy=value;
      copy.add_shifted(sum,-7);
      IntegerLaurent added=big;
      added.add_shifted(expected,-7);
      check(copy,added);
      check(value,big);
      Laurent cancelled(-sign);
      for(int i=0;i<100;++i) cancelled.add_shifted(cancelled,0);
      cancelled.add_shifted(value,0);
      require(cancelled.empty(),"Promoted coefficients failed to cancel");
      Laurent small(2);
      small.add_shifted(value,3);
      IntegerLaurent mixed(2);
      mixed.add_shifted(big,3);
      check(small,mixed);
    }
}

void check_exact_arithmetic()
{
  IntegerLaurent large(1);
  large.coefficients[0]<<=100;
  for(int power:{1,2})
    {
      IntegerLaurent value=large;
      value.coefficients.insert(value.coefficients.end(),{0,-3,5,2,0,1});
      auto expected=value;
      expected.shift(-power);
      expected.add_shifted(value,power);
      expected.negate();
      value.multiply_delta(power);
      require(value.offset==expected.offset && value.coefficients==expected.coefficients,
              "Overlapping loop-factor terms lost exact coefficients");
    }
  Polynomial p=Polynomial::from_integer_laurent(large);
  require(p.to_string()==" + 1267650600228229401496703205376","Large coefficient serialization");
  equal(p,Polynomial(p.to_string(),std::vector<std::string>(1,"A")),"Large coefficient round-trip");
  Polynomial mixed=p;
  mixed.add(0.5);
  Polynomial two(std::vector<std::string>(1,"A")); two.add(2);
  mixed.multiply(two);
  Polynomial expected=p; expected.add(p); expected.add(1);
  equal(mixed,expected,"Exact integer/fraction arithmetic");
  Polynomial alias=p; alias.add(alias);
  IntegerLaurent doubled=large; doubled.add_shifted(large,0);
  equal(alias,Polynomial::from_integer_laurent(doubled),"Exact self-addition");
  const std::vector<std::string> names={"v","A","m1"};
  IntegerLaurent group=large;
  group.offset=-2;
  group.coefficients.insert(group.coefficients.end(),{0,5,-7});
  Polynomial grouped=Polynomial::from_integer_laurent(group,names,{3,-1,2});
  Polynomial direct(names);
  direct.add(0.5);
  direct.add_integer_laurent(group,{-1,2,3});
  grouped.add(0.5);
  equal(direct,grouped,"Sorted variable indices for direct Laurent accumulation");
  group.negate();
  direct.add_integer_laurent(group,{-1,2,3});
  Polynomial half(names);
  half.add(0.5);
  equal(direct,half,"Cancellation left spurious exact Laurent terms");
  grouped.add(Polynomial::from_integer_laurent(group,names,{3,-1,2}));
  equal(grouped,half,"Exact polynomial addition did not cancel");
  bool overflow=false;
  try { direct.add_integer_laurent(group,{std::numeric_limits<long>::max(),0,0}); }
  catch(const std::overflow_error&) { overflow=true; }
  require(overflow && direct==half,"Overflow partially changed Laurent accumulator");
  for(int shift=-7;shift<=7;++shift)
    {
      IntegerLaurent value(1); value.offset=-3;
      value.coefficients.push_back(-2); value.coefficients.push_back(3);
      IntegerLaurent shifted=value; shifted.shift(shift);
      Polynomial expected_shift=Polynomial::from_integer_laurent(value);
      expected_shift.shift_exponents("A",shift);
      equal(Polynomial::from_integer_laurent(shifted),expected_shift,"Dense exponent translation");
      value.multiply_delta();
      Polynomial delta("-A^2-A^(-2)",std::vector<std::string>(1,"A"));
      expected_shift.multiply(delta);
      value.shift(shift);
      equal(Polynomial::from_integer_laurent(value),expected_shift,"Dense loop-factor multiplication");
    }
}
}

int main(int argc,char** argv)
{
  if(argc!=2) return 2;
  try
    {
      // Exercise the rollback data structure independently of graph traversal.
      RollbackUnionFind components(6);
      components.join(0,1); std::size_t a=components.snapshot();
      components.join(2,3); components.join(0,3); std::size_t b=components.snapshot();
      components.join(4,5); components.join(0,5); components.rollback(b);
      require(components.find(0)==components.find(2)&&components.find(4)!=components.find(5),"Nested rollback");
      components.rollback(a);
      require(components.find(0)==components.find(1)&&components.find(0)!=components.find(2),"Outer rollback");

      using Clock=PolynomialDeadline::Clock;
      const auto start=Clock::now();
      const PolynomialDeadline expired(1,start-std::chrono::seconds(2));
      require(expired.expired(),"Expired polynomial deadline");
      require(!PolynomialDeadline(0,start-std::chrono::seconds(2)).expired(),"Unlimited deadline");
      require(!PolynomialDeadline(1).expired(),"Fresh one-second deadline");
      require(expired.used_fraction()>=1 && PolynomialDeadline(0).used_fraction()==0,
              "Incorrect scheduler deadline fraction");
      check_local_pairings();
      check_exact_arithmetic();
      check_decorated_arithmetic();
      check_winding_terms();
      check_state_index<decorated_frontier_detail::Key>();
      check_state_index<decorated_frontier_detail::PackedKey>();
      check_local_loop_merge();
      check_key_width_boundary();
      check_separator_retry(argv[1]);
      check_cusp_word_algebra();
      const char* families[]={"closed","open_sphere","open_plane"};
      for(int family=0;family<3;++family)
        for(int fixture=0;fixture<3;++fixture)
          {
            std::ostringstream path; path<<argv[1]<<"/input/input_diagram_"<<families[family]<<"_"<<fixture<<".txt";
            std::ifstream file(path.str().c_str()); require(bool(file),"Missing fixture");
            std::string line;
            while(std::getline(file,line)) if(!line.empty())
              for(int arrow=0;arrow<(family==0 ? 1 : 2);++arrow)
                {
                  PlanarDiagram diagram(family==2); std::istringstream input(line);
                  diagram.load_from_file_KnotTheory(input);
                  context=path.str()+" arrow="+std::to_string(arrow);
                  check_diagram(diagram,family==2,arrow,family==0);
                }
          }

      // This six-crossing input was the first exact6 batch row whose DBC
      // region graph was reported disconnected. Keep its loop-arrow result
      // and frontier-vs-recursive comparison as a regression case.
      {
        PlanarDiagram diagram(true);
        diagram.load_from_string_extended_gauss_code(
          "1 2 3 -3 -2 -1 -4 -5 -6 4 5 6 -+--+- 1 5",false);
        context="Reported six-crossing DBC failure loop-arrow case";
        check_diagram(diagram,true,true,false);
        PolynomialInvariant arrow_engine(diagram,true,true);
        require(arrow_engine.get_polynomial_recursive("frontier",true).to_string()==
                " - A^(2)*v - A^(4)",
                "Reported six-crossing loop-arrow polynomial changed");

        Polynomial reference=arrow_engine.get_polynomial_recursive("legacy",true);
        arrow_engine.set_frontier_limits(1,1);
        bool limited=false;
        try { arrow_engine.get_polynomial_recursive("frontier",true); }
        catch(const FrontierLimit&) { limited=true; }
        require(limited,"Planar loop-arrow frontier budget did not trigger");
        equal(reference,arrow_engine.get_polynomial_recursive("auto",true),
              "Planar loop-arrow budget fallback");
        arrow_engine.set_frontier_limits(65536,4194304);
        equal(reference,arrow_engine.get_polynomial_recursive("frontier",true),
              "Planar loop-arrow reuse after budget exhaustion");

        FrontierStatistics expired_statistics;
        bool timed_out=false;
        try
          {
            decorated_frontier(diagram.get_crossings(),false,true,std::set<int>(),
              65536,4194304,expired,expired_statistics);
          }
        catch(const std::runtime_error&) { timed_out=true; }
        require(timed_out,"Expired decorated-frontier deadline did not trigger");
      }

      // Deterministic spatial curves give valid planar diagrams with diverse
      // endpoints, faces, self-loops, and crossing patterns, without assuming
      // an arbitrary Gauss word is realizable in the plane.
      std::mt19937 random(42);
      std::uniform_real_distribution<double> coordinate(-1,1);
      for(int trial=0;trial<32;++trial)
        {
          std::vector<double> x(8),y(8),z(8);
          for(int i=0;i<8;++i) { x[i]=coordinate(random); y[i]=coordinate(random); z[i]=coordinate(random); }
          for(int family=1;family<3;++family)
            {
              Polygon polygon(x,y,z,family==0,false);
              context="Spatial trial "+std::to_string(trial)+" family="+std::to_string(family);
              PlanarDiagram diagram=polygon.get_planar_diagram(0.23,0.47,1,family==2);

              for(int arrow=0;arrow<(family==0 ? 1 : 2);++arrow)
                check_diagram(diagram,family==2,arrow,family==0);
            }
        }

      // Exercise the bounded ordering search above its 16-crossing cutoff
      // against independent recursion on unsimplified, realizable diagrams.
      int ordered=0;
      for(int trial=0;trial<100 && ordered<3;++trial)
        {
          std::vector<double> x(14),y(14),z(14);
          for(int i=0;i<14;++i) { x[i]=coordinate(random); y[i]=coordinate(random); z[i]=coordinate(random); }
          Polygon polygon(x,y,z,false,false);
          for(bool planar:{true,false})
            {
              auto diagram=polygon.get_planar_diagram(0.23,0.47,1,planar);
              const int n=diagram.get_nb_crossings(true);
              if(n<16 || n>19) continue;
              for(bool arrow:{true,false})
                {
                  PolynomialInvariant engine(diagram,planar,arrow);
                  engine.set_timeout(10);
                  const auto reference=engine.get_polynomial_recursive("recursive-simplify",true);
                  equal(reference,engine.get_polynomial_recursive("frontier",true),"Reordered smoothing sum");
                }
              if(planar) ++ordered;
            }
        }
      require(ordered==3,"Missing medium-sized ordering cases");

      for(int crossings=10;crossings<=20;crossings+=10)
        {
          context="Weaving braid "+std::to_string(crossings);
          PlanarDiagram diagram(false);
          diagram.load_from_file_KnotTheory(std::string(argv[1])+"/input/frontier_weaving_"+std::to_string(crossings)+".pd");
          check_diagram(diagram,false,false,true);
          std::vector<Crossing> mirrored=diagram.get_crossings();
          for(std::size_t c=0;c<mirrored.size();++c) std::swap(mirrored[c].arc1,mirrored[c].arc3);
          PlanarDiagram mirror(mirrored,false);
          FrontierStatistics statistics;
          IntegerLaurent original=frontier_jones(diagram.get_crossings(),true,diagram.get_writhe(),65536,4194304,PolynomialDeadline(10),statistics);
          long inverse_offset=-original.highest();
          std::reverse(original.coefficients.begin(),original.coefficients.end()); original.offset=inverse_offset;
          PolynomialInvariant mirror_engine(mirror,false);
          equal(Polynomial::from_integer_laurent(original),mirror_engine.get_polynomial_recursive("frontier",true),"Mirror substitutes A^-1");
        }

      context="Connected sum of 40 trefoils";
      {
        std::ifstream file((std::string(argv[1])+"/input/frontier_random_braids.pd").c_str());
        require(bool(file),"Missing random braid fixtures");
        std::string line;
        int number=0;
        while(std::getline(file,line)) if(!line.empty())
          {
            context="Random braid "+std::to_string(++number);
            PlanarDiagram diagram(false); diagram.load_from_string_KnotTheory(line);
            check_diagram(diagram,false,false,true);
          }
        require(number==24,"Incomplete random braid fixtures");
      }
      context="Connected sum of 40 trefoils";
      PlanarDiagram composite(false);
      composite.load_from_file_KnotTheory(std::string(argv[1])+"/input/frontier_trefoil_sum_40.pd");
      Polynomial factor("A^4+A^12-A^16",std::vector<std::string>(1,"A"));
      Polynomial expected_composite=Polynomial::from_integer_laurent(IntegerLaurent(1));
      for(int factor_index=0;factor_index<40;++factor_index) expected_composite.multiply(factor);
      PolynomialInvariant composite_engine(composite,false);
      Polynomial composite_result=composite_engine.get_polynomial_recursive("frontier",true);
      equal(expected_composite,composite_result,"Independent connected-sum product beyond double precision");
      equal(composite_result,Polynomial(composite_result.to_string(),std::vector<std::string>(1,"A")),"Large invariant serialization round-trip");

      const std::vector<std::string> annular_variables={"A","v"};
      FrontierStatistics annular_statistics;
      std::map<std::pair<int,int>,IntegerLaurent> ordinary_decorated=decorated_frontier(
        composite.get_crossings(),true,false,std::set<int>(),65536,4194304,PolynomialDeadline(10),annular_statistics);
      Polynomial ordinary_annular=assemble_decorated_frontier(
        ordinary_decorated,annular_variables,true,true,false,composite.get_writhe());
      Polynomial expected_annular(composite_result.to_string(),annular_variables);
      equal(expected_annular,ordinary_annular,"Decorated closed frontier delta normalization");

      std::set<int> one_marked_arc; one_marked_arc.insert(0);
      FrontierStatistics marked_statistics;
      std::map<std::pair<int,int>,IntegerLaurent> marked_decorated=decorated_frontier(
        composite.get_crossings(),true,false,one_marked_arc,65536,4194304,PolynomialDeadline(10),marked_statistics);
      Polynomial marked_annular=assemble_decorated_frontier(
        marked_decorated,annular_variables,true,true,false,composite.get_writhe());
      Polynomial expected_marked=expected_annular;
      Polynomial v(annular_variables); v.add(1,"v");
      expected_marked.multiply(v,true);
      equal(expected_marked,marked_annular,"One marked arc makes exactly one essential closed loop");

      context="Resource limits";
      PlanarDiagram trefoil(false);
      trefoil.load_from_string_KnotTheory("PD[X[0,3,1,4],X[2,5,3,0],X[4,1,5,2]];");
      PolynomialInvariant engine(trefoil,false);
      Polynomial reference=engine.get_polynomial_recursive("legacy",true);
      engine.set_frontier_limits(1,1);
      bool limited=false;
      try { engine.get_polynomial_recursive("frontier",true); }
      catch(const FrontierLimit&) { limited=true; }
      require(limited,"Frontier resource limit did not trigger");
      equal(reference,engine.get_polynomial_recursive("auto",true),"Fallback after budget exhaustion");
      engine.set_frontier_limits(65536,4194304);
      equal(reference,engine.get_polynomial_recursive("frontier",true),"Reuse after budget exhaustion");
      FrontierStatistics statistics;
      bool timed_out=false;
      try { frontier_jones(trefoil.get_crossings(),true,trefoil.get_writhe(),65536,4194304,expired,statistics); }
      catch(const std::runtime_error&) { timed_out=true; }
      require(timed_out,"Frontier timeout did not trigger");

      std::cout<<comparisons<<" enhanced-engine comparisons passed\n";
    }
  catch(const std::exception& error)
    { std::cerr<<context<<": "<<error.what()<<"\n"; return 1; }
  return 0;
}
