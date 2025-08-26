#include "router.hh"

#include <iostream>

using namespace std;

// Dummy implementation of an IP router

// Given an incoming Internet datagram, the router decides
// (1) which interface to send it out on, and
// (2) what next hop address to send it to.

// For Lab 6, please replace with a real implementation that passes the
// automated checks run by `make check_lab6`.

// You will need to add private members to the class declaration in `router.hh`

template <typename... Targs>
void DUMMY_CODE(Targs &&... /* unused */) {}

//! \param[in] route_prefix The "up-to-32-bit" IPv4 address prefix to match the datagram's destination address against
//! \param[in] prefix_length For this route to be applicable, how many high-order (most-significant) bits of the route_prefix will need to match the corresponding bits of the datagram's destination address?
//! \param[in] next_hop The IP address of the next hop. Will be empty if the network is directly attached to the router (in which case, the next hop address should be the datagram's final destination).
//! \param[in] interface_num The index of the interface to send the datagram out on.
void Router::add_route(const uint32_t route_prefix,
                       const uint8_t prefix_length,
                       const optional<Address> next_hop,
                       const size_t interface_num) {
    cerr << "DEBUG: adding route " << Address::from_ipv4_numeric(route_prefix).ip() << "/" << int(prefix_length)
         << " => " << (next_hop.has_value() ? next_hop->ip() : "(direct)") << " on interface " << interface_num << "\n";

    _route_table.push_back({route_prefix, prefix_length, next_hop, interface_num}) ;   
}

uint32_t safe_right_shift(uint32_t x, uint8_t shift) {
    // 确保移位数在有效范围内（0 ~ 31）
    if (shift >= 32) {
        return 0;
    }
    return x >> shift;
}

//! \param[in] dgram The datagram to be routed
void Router::route_one_datagram(InternetDatagram &dgram) {
    // Your code here.
    IPv4Header& dgram_head = dgram.header();
    
    uint32_t dst_ip = dgram.header().dst;
    int  max_match_len = -1;
    route_entry match_route{};
    for(auto entry : _route_table){
        uint8_t prefix_len = entry.prefix_length;
        if(prefix_len > max_match_len &&
         safe_right_shift(dst_ip, 32 - prefix_len) 
         == safe_right_shift(entry.route_prefix, 32 - prefix_len) ){
            max_match_len =  prefix_len;
            match_route = entry;
         } 
    }
    
    if(max_match_len == -1 || dgram_head.ttl <= 1) return;
    dgram_head.ttl--;
    
    AsyncNetworkInterface& send_interface =  interface(match_route.interface_num);
    
    auto optional_next_hop = match_route.next_hop;
    Address next_hop  = optional_next_hop.has_value() ? optional_next_hop.value() : Address::from_ipv4_numeric(dst_ip);
    send_interface.send_datagram(dgram, next_hop );
    
}

void Router::route() {
    // Go through all the interfaces, and route every incoming datagram to its proper outgoing interface.
    for (auto &interface : _interfaces) {
        auto &queue = interface.datagrams_out();
        while (not queue.empty()) {
            route_one_datagram(queue.front());
            queue.pop();
        }
    }
}
