#ifndef analysis_utils_ROOT_MakeTGraph_hpp
#define analysis_utils_ROOT_MakeTGraph_hpp

// ROOT
#include <TGraph.h>
#include <Rtypes.h>
#include <TH1D.h> 
#include <TAxis.h>  
// fmt
#include <fmt/format.h> 
// stdlib
#include <stdexcept> 
#include <span> 
#include <limits> 

namespace analysis_utils
{
namespace ROOT
{

/// @brief Produce newly allocated TGraph, from given spans. It's OK if these arrays go out-of-scope after new TGraph returned; TGraph makes its own copy.
/// @param pts_x array of x-points
/// @param pts_y array of y-points
/// @return heap-allocated TGraph 
TGraph* MakeTGraph(std::span<const double> pts_x, std::span<const double> pts_y)
{
    if (pts_x.size() != pts_y.size()) 
        throw std::invalid_argument(fmt::format(
            "in <MakeTGraph>: "
            " input span sizes don't match: {} vs {}", pts_x.size(), pts_y.size()
        ));
    
    if (pts_x.empty()) 
        throw std::invalid_argument("in <MakeTGraph>: "
            " arrays given are empty"
        );

    // make sure there aren't too many points to construct a TGraph
    if (pts_x.size() >= std::numeric_limits<Int_t>::max()) 
        throw std::invalid_argument(fmt::format(
            "in <MakeTGraph>: "
            " too many points for a TGraph; max array size is is: {}, passed array size is: {}", 
            std::numeric_limits<Int_t>::max(), pts_y.size()
        ));

    return new TGraph(static_cast<Int_t>(pts_x.size()), pts_x.data(), pts_y.data()); 
}

/// @brief Produce newly allocated TGraph, from given spans. It's OK if these arrays go out-of-scope after new TGraph returned; TGraph makes its own copy.
/// @param pts_x array of x-points
/// @param pts_y array of y-points
/// @return heap-allocated TGraph 
TGraph* MakeTGraph(TH1D* h)
{
    if (!h) throw std::invalid_argument("in <MakeTGraph(TH1*)>: passed null histogram"); 
    
    auto xax = h->GetXaxis(); 

    return new TGraph(
        xax->GetNbins(), 
        xax->GetXbins()->GetArray(), 
        h->GetArray()
    ); 
}


}
}

#endif