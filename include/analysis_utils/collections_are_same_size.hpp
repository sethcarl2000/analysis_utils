#ifndef analysis_utils_collections_are_same_size_hpp
#define analysis_utils_collections_are_same_size_hpp

#include <concepts>
#include <limits>
#include <cstddef> 
#include <initializer_list>

namespace analysis_utils
{

/// @brief concept requiring type 'T' to have method 'std::size_t T::size()'; 
template<typename T> concept HasSize = requires(T&& t) {
    { t.size() } -> std::same_as<std::size_t>; 
}; 

/// @brief If all objects are the same size, then returns the shared size of all collections. otherwise, returns numeric_limits<size_t>::max(); 
template<HasSize T, typename ...Args> std::size_t same_size_or_size_t_max(T&& first, Args&&... args)
{
    static constexpr auto max_sizet = std::numeric_limits<std::size_t>::max(); 

    if constexpr (sizeof...(args) == 0) {
        return first.size(); 
    } else {
        return (first.size() == same_size_or_size_t_max(args...)) ? first.size() : max_sizet; 
    }
}

/// @return 'true', if all collections are the same size (and less than the maximum possible value of size_t). 'false' otherwise
template<typename ...Args> bool collections_are_same_size(Args&&... args)
{
    static constexpr auto max_sizet = std::numeric_limits<std::size_t>::max(); 
    return same_size_or_size_t_max(args...) != max_sizet; 
}



}


#endif