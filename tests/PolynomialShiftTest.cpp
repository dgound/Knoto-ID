#include "Polynomial.hh"
#include <limits>
#include <vector>

namespace {
void require(bool condition,const char* message)
{
  if(!condition) throw std::runtime_error(message);
}

void compare_with_product(const Polynomial& input,const std::string& variable,long shift)
{
  Polynomial actual=input;
  actual.shift_exponents(variable,shift);
  Polynomial monomial(input.get_variable_names());
  monomial.add(1,variable,shift);
  Polynomial expected=input;
  expected.multiply(monomial);
  if(!(actual==expected))
    std::cerr<<"Input:"<<input<<"; variable="<<variable<<"; shift="<<shift
             <<"; actual:"<<actual<<"; expected:"<<expected<<"\n";
  require(actual==expected,"shift differs from general multiplication");
  actual.shift_exponents(variable,-shift);
  Polynomial identity(input.get_variable_names());
  identity.add(1);
  Polynomial canonical_input=input;
  canonical_input.multiply(identity); // Parsing may retain explicit zero terms.
  require(actual==canonical_input,"inverse shift did not restore the polynomial");
}

unsigned long next_random(unsigned long& state)
{
  state=(1664525UL*state+1013904223UL)&0xffffffffUL;
  return state;
}
}

int main()
{
  try
    {
      // Deliberately unsorted: the implementation must use the variable table.
      std::vector<std::string> variables;
      variables.push_back("v"); variables.push_back("A"); variables.push_back("L1");
      Polynomial input("3*A^(-7)*v^2-2*A^4*L1+5",variables);
      Polynomial expected("3*A^(-4)*v^2-2*A^7*L1+5*A^3",variables);
      Polynomial actual=input;
      actual.shift_exponents("A",3);
      require(actual==expected,"explicit multivariate result is incorrect");
      require(actual.get_variable_names()==input.get_variable_names(),"variable table changed");

      const char* cases[]={"0","1","-3*A^(-4)","A-A+v-v",
                           "3*A^(-7)*v^2-2*A^4*L1+5"};
      for(unsigned i=0;i<sizeof(cases)/sizeof(cases[0]);++i)
        for(unsigned j=0;j<variables.size();++j)
          for(long shift=-13;shift<=13;++shift)
            compare_with_product(Polynomial(cases[i],variables),variables[j],shift);

      Polynomial fractional(variables); // The text parser accepts integers only.
      fractional.add(0.5,"A",-2);
      fractional.add(-0.25,"v",1);
      fractional.add(2,"L1",1);
      for(unsigned j=0;j<variables.size();++j)
        compare_with_product(fractional,variables[j],-3);

      // Small integer coefficients remain exact in the existing double storage.
      // The general multiplier is retained as a separate arithmetic reference.
      unsigned long state=42;
      for(int trial=0;trial<1000;++trial)
        {
          std::ostringstream expression;
          for(int term=0;term<20;++term)
            {
              long coefficient=static_cast<long>(next_random(state)%19)-9;
              if(coefficient>=0) expression<<"+";
              expression<<coefficient;
              for(unsigned j=0;j<variables.size();++j)
                expression<<"*"<<variables[j]<<"^("<<static_cast<long>(next_random(state)%21)-10<<")";
            }
          Polynomial generated(expression.str(),variables);
          for(unsigned j=0;j<variables.size();++j)
            compare_with_product(generated,variables[j],static_cast<long>(next_random(state)%27)-13);
        }

      actual=input;
      bool caught=false;
      try { actual.shift_exponents("missing",0); }
      catch(const std::invalid_argument&) { caught=true; }
      require(caught&&actual==input,"unknown variable must throw without mutation");

      const long limits[]={std::numeric_limits<long>::min(),std::numeric_limits<long>::max()};
      for(int i=0;i<2;++i)
        {
          Polynomial edge(variables);
          edge.add(2,"A",limits[i]);
          edge.add(3,"A",0);
          Polynomial original=edge;
          caught=false;
          try { edge.shift_exponents("A",i==0 ? -1 : 1); }
          catch(const std::overflow_error&) { caught=true; }
          require(caught&&edge==original,"overflow must throw without partial mutation");

          Polynomial constant(variables);
          constant.add(2);
          constant.shift_exponents("A",limits[i]);
          Polynomial endpoint(variables);
          endpoint.add(2,"A",limits[i]);
          require(constant==endpoint,"valid extreme shift was rejected");
        }
      std::cout<<"Polynomial exponent-shift checks passed\n";
    }
  catch(const std::exception& error)
    {
      std::cerr<<error.what()<<"\n";
      return 1;
    }
  return 0;
}
