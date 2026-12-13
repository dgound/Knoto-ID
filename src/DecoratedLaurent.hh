#ifndef KNOTOID_DECORATED_LAURENT_HH
#define KNOTOID_DECORATED_LAURENT_HH

#include "IntegerLaurent.hh"
#include "CoefficientAllocator.hh"
#include <cstdint>
#include <memory>

namespace decorated_frontier_detail
{
  // In the sweep's (e+k)/2 coordinates, delta shifts by +/-1. Contributions
  // to one decorated state usually occupy only every other slot. Track the
  // stride per polynomial, widening on a merge with different parity.
  class Laurent
  {
    using Coefficient=std::int64_t;
    static constexpr Coefficient limit=std::numeric_limits<Coefficient>::max();
    long offset=0;
    int stride=2;
    Coefficient bound=0;
    using Buffer=std::vector<Coefficient,CoefficientAllocator<Coefficient>>;
    Buffer values;
    std::unique_ptr<IntegerLaurent> wide;

    long highest() const
    {
      return IntegerLaurent::checked_add(offset,stride*(static_cast<long>(values.size())-1));
    }

    // Maintain |coefficient| <= bound <= INT64_MAX, excluding INT64_MIN.
    // Tighten only when the cheap triangle bound would require promotion.
    Coefficient magnitude() const
    {
      Coefficient peak=0;
      for(auto v:values) peak=std::max(peak,v<0 ? -v : v);
      return peak;
    }

    IntegerLaurent& promote()
    {
      if(!wide)
        {
          wide.reset(new IntegerLaurent(dense()));
          Buffer().swap(values);
        }
      return *wide;
    }

    void normalize()
    {
      while(!values.empty() && !values.back()) values.pop_back();
      if(values.empty()) { offset=bound=0; stride=2; return; }
      std::size_t first=0;
      while(!values[first]) ++first;
      if(first)
        {
          values.erase(values.begin(),values.begin()+first);
          offset=IntegerLaurent::checked_add(offset,stride*static_cast<long>(first));
        }
    }

  public:
    Laurent()=default;
    explicit Laurent(int constant)
    {
      if(constant) values.push_back(constant);
      bound=constant<0 ? -Coefficient(constant) : constant;
    }
    Laurent(Laurent&&) noexcept=default;
    Laurent& operator=(Laurent&&) noexcept=default;
    Laurent(const Laurent& other) { *this=other; }
    Laurent& operator=(const Laurent& other)
    {
      if(this==&other) return *this;
      offset=other.offset;
      stride=other.stride;
      bound=other.bound;
      values=other.values;
      wide.reset(other.wide ? new IntegerLaurent(*other.wide) : nullptr);
      return *this;
    }

    std::size_t size() const { return wide ? wide->coefficients.size() : values.size(); }
    bool empty() const { return size()==0; }

    IntegerLaurent dense() const
    {
      if(wide) return *wide;
      IntegerLaurent result;
      if(values.empty()) return result;
      result.offset=offset;
      result.coefficients.resize(stride*(values.size()-1)+1);
      for(std::size_t i=0;i<values.size();++i) result.coefficients[stride*i]=values[i];
      return result;
    }

    void add_shifted(const Laurent& other,long shift)
    {
      if(other.empty()) return;
      if(this==&other) { Laurent copy(other); add_shifted(copy,shift); return; }
      if(wide || other.wide)
        {
          if(other.wide) promote().add_shifted(*other.wide,shift);
          else wide->add_shifted(other.dense(),shift);
          return;
        }
      const long low=IntegerLaurent::checked_add(other.offset,shift);
      const long high=IntegerLaurent::checked_add(other.highest(),shift);
      if(values.empty()) { *this=other; offset=low; return; }

      Coefficient increment=other.bound;
      if(bound>limit-increment)
        {
          bound=magnitude();
          increment=other.magnitude();
          if(bound>limit-increment)
            { promote().add_shifted(other.dense(),shift); return; }
        }
      const long start=std::min(offset,low),finish=std::max(highest(),high);
      const auto span=static_cast<unsigned long>(finish)-static_cast<unsigned long>(start);
      if(span>4000000UL) throw std::length_error("Dense Laurent exponent span exceeds limit");
      // Most merges have the same parity. When the incoming coefficients
      // fit, add a contiguous span with no resize or stride conversion.
      if(stride==other.stride && start==offset && finish==highest() &&
         (stride==1 || (low&1)==(offset&1)))
        {
          auto* out=values.data()+(low-offset)/stride;
          for(std::size_t i=0;i<other.values.size();++i) out[i]+=other.values[i];
          bound+=increment;
          if(!values.front() || !values.back()) normalize();
          return;
        }
      const int step=(other.stride==1 || ((low-offset)&1)) ? 1 : stride;
      const std::size_t count=span/step+1;
      if(start<offset && step==stride && count<=values.capacity())
        {
          const auto old_size=values.size();
          const std::size_t first=(offset-start)/step;
          values.resize(count);
          std::move_backward(values.begin(),values.begin()+old_size,values.begin()+first+old_size);
          std::fill_n(values.begin(),first,0);
          offset=start;
        }
      else if(start<offset || step!=stride)
        {
          Buffer expanded(count);
          const std::size_t first=(offset-start)/step;
          for(std::size_t i=0;i<values.size();++i) expanded[first+i*(stride/step)]=values[i];
          values.swap(expanded);
          offset=start;
          stride=step;
        }
      else values.resize(count);
      const std::size_t first=(low-offset)/stride;
      const int spacing=other.stride/stride;
      if(spacing==1)
        {
          auto* out=values.data()+first;
          for(std::size_t i=0;i<other.values.size();++i) out[i]+=other.values[i];
        }
      else for(std::size_t i=0;i<other.values.size();++i) values[first+i*spacing]+=other.values[i];
      bound+=increment;
      normalize();
    }

    void multiply_delta()
    {
      if(wide) { wide->multiply_delta(1); return; }
      if(values.empty()) return;
      if(bound>limit/2)
        {
          bound=magnitude();
          if(bound>limit/2) { promote().multiply_delta(1); return; }
        }
      const long low=IntegerLaurent::checked_add(offset,-1);
      IntegerLaurent::checked_add(highest(),1);
      const std::size_t gap=2/stride;
      values.resize(values.size()+gap);
      for(std::size_t i=values.size();i-- > 0;)
        values[i]=-values[i]-(i>=gap ? values[i-gap] : 0);
      bound*=2;
      offset=low;
    }
  };
}
#endif
