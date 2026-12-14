#ifndef analysis_utils_grid_interpolator_hpp
#define analysis_utils_grid_interpolator_hpp

// fmt
#include <fmt/format.h>
// stdlib
#include <cmath> 
#include <concepts> 
#include <span> 
#include <iostream> 
#include <stdexcept> 

namespace analysis_utils
{

/*
*   Multilinear grid interpolation. 
*   Basically, given a number of dimensions 'N', consider a N-dimensional hypercube. 
*   As it turns out, if you know the value for some function at each of the vertices of the hypercube, and you want to  
*   Linearly interpolate in the interior of the cube, you can just perorm recursive interpolations to lower and lower dimensions
*   Until you get to 1D. 
*
*   Example:  let x,y,z \in [0,1].  
*
*   z0 ---|---- z1 
*         ^ <- x 
*   let z(x) ~= F(z0,z1;x) = z1 + (z1 - z0)*x 
*
*
*   z10 ------- z11
*    |           |
*    |           |
*    |  + <-x,y  | 
*    |           |  
*   z00 ------- z01
*   
*  then: 
*  z(x,y) ~= F( F(z00,z01,x), F(z10,z11,x), y )
*                ^ recursion! 
*
*  And so forth for 3D. 
*
*  -Seth H (19 Oct 2026)
*
*
*   Update: In order to modify the code to accept any class which defines some basic arithmetic operations, I asked claude 
*   for some advice. (See beneath code for copy-pased chat) - Seth, 12 Dec 2026
*
*/

template<int N> constexpr int grid_interpolator_stride_size()
{
    static_assert(N >= 1, "Dimension of grid must be >= 1"); 

    if constexpr (N <= 1) { return 1; }
    else { return grid_interpolator_stride_size<N-1>() * 2; }
}

template<int N> constexpr int grid_interpolator_grid_size() noexcept
{
    static_assert(N >= 1, "Dimension of grid must be >= 1"); 

    if constexpr (N <= 1) { return 2; }
    else { return 2*grid_interpolator_grid_size<N-1>(); }
}

// some basic arithmetic operations which are required for a class to work for grid interpolation 
template<typename T> concept DefinesTimesAndAdd = requires(const T& a, double x) {
    { a * x } -> std::same_as<T>; 
    { a + a } -> std::same_as<T>; 
}; 

/// @brief Perform basic grid interpolation. See code body for documentation. 
/// @tparam N Dimension of grid. 1=1D linear interpolation, 2=2D grid, etc. 
/// @param Z Function values to interpolate between (vertices of the hypercube). Array is indexed as binary, i.e., for a 3D cube, Z[0] is the x=y=z=0 point, Z[1] is x=1 & y=z=0, Z[3] is x=y=1 & z=0, and Z[7] is x=y=z=1.
/// @param X normalized 'arg' for each axis (coordinate within hypercube, where each side-length is 1). For a 3D cube, x = X[0], and z = X[2] in above convention. x=0 is the Z[0] point, and x=1 is the Z[1] point.  
/// @return multi-linear interpolation of values of 'Z', based on interpolation parameters 'X' 
template<DefinesTimesAndAdd T, int N> T grid_interpolate(const T* Z, const double* X)
{   
    static_assert(N >= 1, "Dimension of grid must be >= 1"); 


    double x = X[N-1];
    if constexpr (N<=1) { // this is the 'lowest level' of the interpolation 

        T z0 = Z[0]; 
        T z1 = Z[1]; 

        return z0*(1. - x) + z1*x; 

    } else {
        
        // perform recursive interpolation for the lower-rank dimensions. 
        // this function is called recursively, until we reach the lowest-level 1d interpolation. 

        int stride = grid_interpolator_stride_size<N>(); 

        T z0 = grid_interpolate<T, N-1>(Z+0,      X); 
        T z1 = grid_interpolate<T, N-1>(Z+stride, X); 

        return z0*(1. - x) + z1*x; 
    }
}

};

/*

Me: 
I want you to take a look at the following code snippet: 


// some basic arithmetic operations which are required for a class to work for grid interpolation 
template<typename T> concept DefinesTimesAndAdd = requires(T&& a, double _x) {
    { a * _x } -> std::same_as<T>; 
    { a + a } -> std::same_as<T>; 
};

And tell me if in the std::same_as<T> lines of the concept, does this has any sensitivity to whether the operator+ and operator* of class T is sensitive to whether those methods return a reference or copy of T?


Claude Opus 5.3: 
Yes, it is sensitive to that. In a compound requirement { E } -> C<T>, the constraint is checked against decltype((E)), which includes the value category of the expression. So std::same_as<T> is effectively asking for a prvalue of exactly type T.

Return type of operator+ / operator*	decltype((a + a))	Satisfies same_as<T>?
T (by value)	T	Yes
T&	T&	No
const T&	const T&	No
T&&	T&&	No
const T (by value)	const T	No

The last row catches people out. Returning const T by value is an old idiom for preventing (a + b) = c, but same_as treats const T as a different type from T.

cpp
struct Good { Good operator+(const Good&) const; Good operator*(double) const; };
struct Bad  { Bad& operator+(const Bad&);        Bad& operator*(double); };

static_assert( DefinesTimesAndAdd<Good>);
static_assert(!DefinesTimesAndAdd<Bad>);   // returns Bad&, decltype((expr)) is Bad&

Returning a reference from a binary operator+ or operator* is unusual anyway, since it would have to return a reference to an existing object. In practice the concept mostly works as intended. The cases where it bites are:

Types that return const T.
Expression-template types (Eigen-style), where a * x returns a lazy proxy rather than T.
Compound-assignment-style operators written by mistake as the binary form.

If you want to accept any of those, loosen the constraint. Two options:

cpp
// Accepts T, const T, T&, const T&, and anything implicitly convertible to T
template<typename T> concept DefinesTimesAndAdd = requires(const T& a, double x) {
    { a * x } -> std::convertible_to<T>;
    { a + a } -> std::convertible_to<T>;
};

// Accepts T, const T, T&, const T&, T&&, but NOT convertible proxy types
template<typename T> concept DefinesTimesAndAdd = requires(const T& a, double x) {
    requires std::same_as<std::remove_cvref_t<decltype(a * x)>, T>;
    requires std::same_as<std::remove_cvref_t<decltype(a + a)>, T>;
};

I also changed T&& to const T& in both. With T&& a, the concept requires the operators to be callable on a non-const lvalue, so a type whose operators are non-const members would pass even though it can't be used with const grid data. const T& is usually what interpolation code actually needs. If you keep T&&, note that when T is deduced as an lvalue reference type, reference collapsing changes what is being tested.



*/ 

#endif