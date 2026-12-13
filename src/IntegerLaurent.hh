#ifndef KNOTOID_INTEGER_LAURENT_HH
#define KNOTOID_INTEGER_LAURENT_HH

#include <boost/multiprecision/cpp_int.hpp>
#include <vector>
#include <limits>
#include <stdexcept>
#include <algorithm>

// Dense, offset-indexed integer Laurent polynomial used by the frontier engine.
// cpp_int keeps cancellation and accumulation exact even beyond 2^53 or 2^63.
class IntegerLaurent
{
public:
  typedef boost::multiprecision::cpp_int Integer;
  long offset;
  std::vector<Integer> coefficients;
  IntegerLaurent():offset(0) {}
  explicit IntegerLaurent(int constant):offset(0)
  { if(constant) coefficients.push_back(constant); }
  static long checked_add(long a,long b)
  {
    if((b>0&&a>std::numeric_limits<long>::max()-b)||
       (b<0&&a<std::numeric_limits<long>::min()-b))
      throw std::overflow_error("Laurent exponent overflow");
    return a+b;
  }
  bool empty() const { return coefficients.empty(); }
  long highest() const { return checked_add(offset,static_cast<long>(coefficients.size())-1); }
  void normalize()
  {
    while(!coefficients.empty()&&coefficients.back()==0) coefficients.pop_back();
    std::size_t first=0;
    while(first<coefficients.size()&&coefficients[first]==0) ++first;
    if(first) { coefficients.erase(coefficients.begin(),coefficients.begin()+first); offset=checked_add(offset,first); }
    if(empty()) offset=0;
  }
  void shift(long amount)
  {
    if(empty()) return;
    checked_add(highest(),amount);
    offset=checked_add(offset,amount);
  }
  void negate() { for(std::size_t i=0;i<coefficients.size();++i) coefficients[i]=-coefficients[i]; }
  void add_shifted(const IntegerLaurent& other,long amount)
  {
    if(other.empty()) return;
    if(this==&other) { IntegerLaurent copy(other); add_shifted(copy,amount); return; }
    long low=checked_add(other.offset,amount), high=checked_add(other.highest(),amount);
    if(empty()) { *this=other; shift(amount); return; }
    long start=std::min(offset,low), finish=std::max(highest(),high);
    // Also bounds accidental dense allocations for widely separated exponents.
    if(static_cast<unsigned long>(finish)-static_cast<unsigned long>(start)>4000000UL)
      throw std::length_error("Dense Laurent exponent span exceeds limit");
    std::size_t size=static_cast<unsigned long>(finish)-static_cast<unsigned long>(start)+1;
    if(start<offset)
      {
        std::vector<Integer> expanded(size);
        for(std::size_t i=0;i<coefficients.size();++i) expanded[i+offset-start]=coefficients[i];
        coefficients.swap(expanded); offset=start;
      }
    else coefficients.resize(size);
    for(std::size_t i=0;i<other.coefficients.size();++i)
      coefficients[i+low-offset]+=other.coefficients[i];
    normalize();
  }
  void multiply_delta(int power=2)
  {
    if(empty()) return;
    if(power!=1 && power!=2) throw std::invalid_argument("Invalid delta power");
    long next_offset=checked_add(offset,-power);
    checked_add(highest(),power);
    // Descending indices leave both inputs intact until their last use.
    const std::size_t stride=2*power;
    coefficients.resize(coefficients.size()+stride);
    for(std::size_t i=coefficients.size();i-- > 0;)
      {
        coefficients[i]=-coefficients[i];
        if(i>=stride) coefficients[i]-=coefficients[i-stride];
      }
    offset=next_offset;
  }
  // Divide exactly by delta=-(A^2+A^-2). The input is left untouched if
  // divisibility fails; a normalized quotient replaces it on success.
  void divide_delta_exact()
  {
    if(empty()) return;
    if(coefficients.size()<5)
      throw std::logic_error("IntegerLaurent is not divisible by delta");

    const std::size_t quotient_size=coefficients.size()-4;
    const long quotient_offset=checked_add(offset,2);
    std::vector<Integer> quotient(quotient_size);
    for(std::size_t i=0;i<quotient_size;++i)
      quotient[i]=-coefficients[i]-(i>=4?quotient[i-4]:Integer(0));

    for(std::size_t i=quotient_size;i<coefficients.size();++i)
      if(coefficients[i]!=-(i>=4?quotient[i-4]:Integer(0)))
        throw std::logic_error("IntegerLaurent is not divisible by delta");

    coefficients.swap(quotient);
    offset=quotient_offset;
    normalize();
  }
};
#endif
