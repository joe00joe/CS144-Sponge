#include "wrapping_integers.hh"
#include <vector>

// Dummy implementation of a 32-bit wrapping integer

// For Lab 2, please replace with a real implementation that passes the
// automated checks run by `make check_lab2`.

template <typename... Targs>
void DUMMY_CODE(Targs &&... /* unused */) {}

using namespace std;

//! Transform an "absolute" 64-bit sequence number (zero-indexed) into a WrappingInt32
//! \param n The input absolute 64-bit sequence number
//! \param isn The initial sequence number
WrappingInt32 wrap(uint64_t n, WrappingInt32 isn) {
    
    return isn + static_cast<uint32_t>(n);
}

//! Transform a WrappingInt32 into an "absolute" 64-bit sequence number (zero-indexed)
//! \param n The relative sequence number
//! \param isn The initial sequence number
//! \param checkpoint A recent absolute 64-bit sequence number
//! \returns the 64-bit sequence number that wraps to `n` and is closest to `checkpoint`
//!
//! \note Each of the two streams of the TCP connection has its own ISN. One stream
//! runs from the local TCPSender to the remote TCPReceiver and has one ISN,
//! and the other stream runs from the remote TCPSender to the local TCPReceiver and
//! has a different ISN.

uint64_t abs_uint64(uint64_t a, uint64_t b){
   return a > b ? a - b : b - a;
}

uint64_t filterMinDifference(const std::vector<uint64_t>& numbers, uint64_t target) {
  
   if(numbers.empty()) throw runtime_error(" numbers is empty! ");
    // 计算最小差值
    uint64_t minDiff = UINT64_MAX;
    for (uint64_t num : numbers) {
        uint64_t diff = abs_uint64(num , target); 
        if (diff < minDiff) {
            minDiff = diff;
        }
    }
    
    for (uint64_t num : numbers) {
        if (abs_uint64(num , target) == minDiff) {
           return num;
        }
    }
    return UINT64_MAX;
}

uint64_t unwrap(WrappingInt32 n, WrappingInt32 isn, uint64_t checkpoint) {
    uint64_t offset = static_cast<uint64_t>( n - isn);
    uint64_t base = (checkpoint >> 32) << 32;
    std::vector<uint64_t> guesses {base - ((1ul << 32)) + offset,
                                   base + offset,
                                   base + ((1ul << 32)) + offset};
    
    return filterMinDifference(guesses, checkpoint);
}
