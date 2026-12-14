#ifndef analysis_utils_table_interpolator_hpp
#define analysis_utils_table_interpolator_hpp

#include <analysis_utils/grid_interpolator.hpp>
#include <analysis_utils/collections_are_same_size.hpp>
// fmt
#include <fmt/format.h>
#include <fmt/ranges.h>
// stdlib
#include <vector>
#include <cstddef>
#include <cmath> 
#include <stdexcept> 
#include <initializer_list> 
#include <span> 
#include <numeric> 

namespace analysis_utils
{

/*** 
 *      Table-based multilinear interpolator. 
 * 
 *      here's an example, to show you how it works. Suppose we wanted to mulit-linearly interpolate over a grid of points in 3D. 
 *      Let's say, for the sake of example, it's the electric potential in some region of 2D space. 
 *      First, we convince ourselves that a multilinear interpolation is an adequate approximation. I can't help you with that part. 
 *      Next, we have grid of samples, say 3x3: 
 *      
 *     * A              
 *      0.122 0.234 0.230       ^ y 
 *      0.113 0.445 0.322           > x  
 *      0.208 0.333 0.190 
 *                       * B 
 * 
 *      Where Points 'A' and 'B' setthe corners of the grid, to fix its position in space. let's say A_{x,y} = (-3, 2.5) B_{x,y} = (0, 4.5)
 *  
 *      to construct a table interpolator with all these parameters, we use the syntax: 
 *      
 *      ```
 *      using namespace analysis_utils; 
 *          
 *      std::vector<double> grid_pts{
 *          0.122, 0.234, 0.230, 
 *          0.113, 0.445, 0.322,
 *          0.208, 0.333, 0.190
 *      }; 
 * 
 *      TableInterpolator field_table({
 *              {3, -3.0,  0.0}, // x-axis 
 *              {3, +2.5, +4.5}  // y-axis 
 *          }, grid_pts
 *      );
 * 
 *      // now, to approximate the value at x,y = (-3.5, 3.0)
 *          
 *      // double potential = field_table({-2.5, 3.0});
 * 
 *      // and if we evaluate the table exactly at point 'A' and/or 'B', we will find: 
 *      std::cout << field_table({-3.0, +2.5}) << "\n"; 
 *      // output: 0.122
 *      std::cout << field_table({0.0, +4.5}) << "\n"; 
 *      // output: 0.190 
 *      ```
 *      - Seth H. 14 Dec 2026 
 */


/// @brief Table-based multilinear interpolator. Performs multi-linear interpolation over the grid of points provided, for a given set of dimensions. 
/// @tparam T Type of object to perform interpolation over. Any class which defines the arithmetic operators (+) and (*) is valid (doubles, vectors, etc). 
/// @tparam D Dimension of the grid (i.e, 1D, 2D)
template<DefinesTimesAndAdd T, std::size_t D> class TableInterpolator {
private: 

    // returns the number of grid-points which are necessary for interpolating within one D-dimensional hyper-cube (i.e.: 4 for 2D, 8 for 3D)
    template<int N> static constexpr int grid_buffer_size() {
        if constexpr (N<=1) { return 2; }
        else { return 2*grid_buffer_size<N-1>(); }
    }

    std::vector<T> fTable{}; 
    struct alignas(64) interp_axis_t { std::size_t n, table_stride; double x0, dx_reciprocal; }; 

    std::array<interp_axis_t, D> fAxes; 

    std::array<std::size_t, grid_buffer_size<D>()> fTableIndices;

public: 

    struct axis_initializer_t { std::size_t n; double min, max; }; 

    /// @brief construct a table-interpolator. given a set of axes, which are specified by {n_pts, min, max}
    /// @param _axes 
    /// @param _table 
    TableInterpolator(
        const std::vector<axis_initializer_t>& _axes, 
        std::span<const T> _table)
    {   
        if (_axes.size() != D) {
            throw std::invalid_argument(fmt::format("<TableInterpolator::ctor>: wrong number of axes for D={}; expected {}, got {}.",D,D,_axes.size())); 
        }
        
        std::size_t total_elems{1};
        std::size_t cube_stride{1}; 
        for (std::size_t i=0; i<D; ++i) {

            const auto& [ n, min, max ] = _axes[i];

            auto& ax = fAxes[i]; 

            ax.table_stride = total_elems;  

            ax.n  = n; 
            ax.x0 = min; 
            ax.dx_reciprocal = ((double)n-1)/(max - min); 

            total_elems *= n; 
        }

        // pre-compute a table of index-offsets, so that we can quickly find the neighbors of each grid-point. 
        // for example, for a 2D 10x10 grid, a single grid-point could be indexed in the lookup table by: 
        //
        //      .      .
        //   ...53____54...     y
        //      |      |        ^   
        //   ...63____64...         > x
        //      .      .
        //
        // so if the starting index is '53', the table of 'offsets' (fTableIndices) needs to read: 
        //
        //      i = 53 + { 0, 1, 10, 11 }
        //
        std::array<bool, D> binary_tick; binary_tick.fill(false); 
        for (auto& index : fTableIndices) {

            index =0;
            for (std::size_t i=0; i<D; i++) {
                if (binary_tick[i]) { index += fAxes[i].table_stride; }
            }

            // roll the binary tick, until all are 'true'. i.e.: 000 -> 100 -> 010 -> 110 -> 001 -> 101, etc. until 111 for 3D  
            for (auto& digit : binary_tick) {
                if (digit==true) { digit=false; } else { digit=true; break; }
            }
        }

        //check if the given dimensions match the size of table given
        if (_table.size() != total_elems) {
            throw std::invalid_argument(fmt::format("<TableInterpolator>: expected {} elements in table, got {}.",
               total_elems, _table.size()
            )); 
        }

        fTable.assign(_table.begin(), _table.end()); 
    }

    /// @brief Perform multi-linear interpolation at the specified coordinate 
    /// @param coords coordinate to perform interpolation at, provided as brace-enclosed list. 
    /// @return Interpolated value. If the provided coordinate is outside of the grid-range, then the nearest two grid-points to the boundary are used to interpolate. 
    T operator()(std::span<const double> coords) const 
    {
        //check if the size of the array is right 
        if (coords.size() != D) {
            throw std::invalid_argument(fmt::format("<TableInterpolator::operator()>: Expected coord. array of size {}, got {}", 
                D, coords.size()
            )); 
        }
        std::vector<double> modulos; modulos.reserve(D); 

        std::size_t starting_index = 0;
        for (std::size_t i=0; i<D; i++) {

            const auto& [ n, table_stride, x0, dx_reciprocal ] = fAxes[i]; 

            double x = coords[i] - x0;

            double x_over_dx = x*dx_reciprocal; 

            const std::size_t i0 = 
                std::min<std::size_t>( n-2, (x > 0. ? static_cast<std::size_t>(std::floor(x_over_dx)) : 0) ); 
            
            // this can be outside the range [0,1], that's fine (extrapolating outside of the grid)
            double modulo = x_over_dx - static_cast<double>(i0); 

            modulos.emplace_back(modulo);  

            starting_index += i0*table_stride; 
        }

        //function values provided at each grid-point 
        std::vector<T> f_values; f_values.reserve(grid_buffer_size<D>()); 

        //use the pre-computed array 'fTableIndices' to find the indices of nearby grid-points in the lookup table 
        for (std::size_t i=0; i<grid_buffer_size<D>(); ++i) 
            f_values.emplace_back( fTable[starting_index + fTableIndices[i]] ); 
        
        return grid_interpolate<T, static_cast<int>(D)>(f_values.data(), modulos.data());
    }

    /// @brief Perform multi-linear interpolation at the specified coordinate 
    /// @param coords coordinate to perform interpolation at, provided as brace-enclosed list. 
    /// @return Interpolated value. If the provided coordinate is outside of the grid-range, then the nearest two grid-points to the boundary are used to interpolate. 
    T operator()(const std::vector<double>& coords) const {
        return (*this)(std::span<const double>(coords)); 
    }

    static_assert(D >= 1, "D of table interpolator must be at least 1"); 
};

}

#endif