#ifndef KNOTOID_COEFFICIENT_ALLOCATOR_HH
#define KNOTOID_COEFFICIENT_ALLOCATOR_HH

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>

namespace decorated_frontier_detail
{
  // Cache only unused native coefficient buffers, by exact capacity.
  // Storage comes from std::allocator, so a buffer moved to another thread
  // can be returned there. No live polynomial shares its coefficients.
  template<class T>
  class CoefficientAllocator
  {
    static_assert(sizeof(T)>=sizeof(T*),"A free buffer must hold a link");
    static constexpr std::size_t largest=128;
    static constexpr std::size_t byte_limit=4*1024*1024;

    struct Cache
    {
      std::array<T*,largest+1> heads{};
      std::array<std::size_t,largest+1> counts{};
      std::size_t bytes=0;

      T* take(std::size_t n) noexcept
      {
        T* p=heads[n];
        std::memcpy(&heads[n],static_cast<const void*>(p),sizeof(T*));
        --counts[n];
        bytes-=n*sizeof(T);
        return p;
      }

      ~Cache()
      {
        for(std::size_t n=1;n<=largest;++n)
          while(heads[n]) std::allocator<T>().deallocate(take(n),n);
      }
    };

    static Cache& cache() noexcept
    {
      static thread_local Cache buffers;
      return buffers;
    }

  public:
    using value_type=T;
    CoefficientAllocator() noexcept=default;
    template<class U> CoefficientAllocator(const CoefficientAllocator<U>&) noexcept {}

    T* allocate(std::size_t n)
    {
      if(n && n<=largest && cache().heads[n]) return cache().take(n);
      return std::allocator<T>().allocate(n);
    }

    void deallocate(T* p,std::size_t n) noexcept
    {
      if(n && n<=largest)
        {
          auto& c=cache();
          if(c.counts[n]<2048 && c.bytes+n*sizeof(T)<=byte_limit)
            {
              // The vector has destroyed all elements. Only the free-list
              // link occupies the block until the next allocation.
              std::memcpy(static_cast<void*>(p),&c.heads[n],sizeof(T*));
              c.heads[n]=p;
              ++c.counts[n];
              c.bytes+=n*sizeof(T);
              return;
            }
        }
      std::allocator<T>().deallocate(p,n);
    }

    template<class U> bool operator==(const CoefficientAllocator<U>&) const noexcept { return true; }
    template<class U> bool operator!=(const CoefficientAllocator<U>&) const noexcept { return false; }
  };
}
#endif
