#include "network_interface.hh"

#include "arp_message.hh"
#include "ethernet_frame.hh"

#include <iostream>

// Dummy implementation of a network interface
// Translates from {IP datagram, next hop address} to link-layer frame, and from link-layer frame to IP datagram

// For Lab 5, please replace with a real implementation that passes the
// automated checks run by `make check_lab5`.

// You will need to add private members to the class declaration in `network_interface.hh`

template <typename... Targs>
void DUMMY_CODE(Targs &&... /* unused */) {}

using namespace std;

//! \param[in] ethernet_address Ethernet (what ARP calls "hardware") address of the interface
//! \param[in] ip_address IP (what ARP calls "protocol") address of the interface
NetworkInterface::NetworkInterface(const EthernetAddress &ethernet_address, const Address &ip_address)
    : _ethernet_address(ethernet_address), _ip_address(ip_address) {
    cerr << "DEBUG: Network interface has Ethernet address " << to_string(_ethernet_address) << " and IP address "
         << ip_address.ip() << "\n";
}


//! \param[in] dgram the IPv4 datagram to be sent
//! \param[in] next_hop the IP address of the interface to send it to (typically a router or default gateway, but may also be another host if directly connected to the same network as the destination)
//! (Note: the Address type can be converted to a uint32_t (raw 32-bit IP address) with the Address::ipv4_numeric() method.)
void NetworkInterface::send_datagram(const InternetDatagram &dgram, const Address &next_hop) {
    // convert IP address of next hop to raw 32-bit representation (used in ARP header)
    const uint32_t next_hop_ip = next_hop.ipv4_numeric();
    auto at_it = _arp_table.find(next_hop_ip);
    if(at_it != _arp_table.end()){
        EthernetFrame frame;
        //set header field 
        EthernetHeader& header = frame.header();
        header.type = EthernetHeader::TYPE_IPv4;
        header.dst = at_it->second.mac;
        header.src = _ethernet_address;
        
        //set payload
        frame.payload() = dgram.serialize();
        _frames_out.push(frame);
    }else{
        auto it = _waiting_ip_packets.find(next_hop_ip);
        //broadcast when  never send arp request or request timer expire 
        if(it == _waiting_ip_packets.end() || it->second.second == 0){
             EthernetFrame frame;
            //set header field 
            EthernetHeader& header = frame.header();
            header.type = EthernetHeader::TYPE_ARP;
            header.dst =  ETHERNET_BROADCAST;
            header.src = _ethernet_address;
            
            //set payload
            ARPMessage arp_msg;
            arp_msg.opcode = ARPMessage::OPCODE_REQUEST;
            arp_msg.sender_ethernet_address = _ethernet_address;
            arp_msg.sender_ip_address = _ip_address.ipv4_numeric();
            arp_msg.target_ethernet_address = std::array<uint8_t, 6>{0x00, 0x00, 0x00, 0x00, 0x00, 0x00}; 
            arp_msg.target_ip_address = next_hop_ip;
            frame.payload() = arp_msg.serialize();
            _frames_out.push(frame);
               
        }

        if(it == _waiting_ip_packets.end()){
                std::queue<InternetDatagram> q;
                q.push(dgram);
                _waiting_ip_packets[next_hop_ip] = {q, 5000}; //5s
        }else{
                it->second.first.push(dgram);
                if(it->second.second == 0){
                   it->second.second = 5000; // reset timer
                }
        }
       
    }
}

//! \param[in] frame the incoming Ethernet frame
optional<InternetDatagram> NetworkInterface::recv_frame(const EthernetFrame &frame) {
    const EthernetHeader& header = frame.header();
    EthernetAddress dst_mac = header.dst;
    if(dst_mac == _ethernet_address ||  dst_mac == ETHERNET_BROADCAST ){
        if(header.type == EthernetHeader::TYPE_IPv4){
           InternetDatagram gram;
           auto result = gram.parse(frame.payload()) ;
           if( result != ParseResult::NoError) return {};
           return gram;
        }
        if(header.type == EthernetHeader::TYPE_ARP){
            ARPMessage  recv_arp_msg;
            auto result = recv_arp_msg.parse(frame.payload());
            if(result != ParseResult::NoError ) return {};
            _arp_table[recv_arp_msg.sender_ip_address]  = {recv_arp_msg.sender_ip_address,
                                                      recv_arp_msg.sender_ethernet_address,
                                                      30000};
            auto it = _waiting_ip_packets.find(recv_arp_msg.sender_ip_address);
            
            if(it != _waiting_ip_packets.end()){
                std::queue<InternetDatagram>& packets = it->second.first;
                while(!packets.empty()){
                    send_datagram(packets.front(), Address::from_ipv4_numeric(it->first));
                    packets.pop();
                }
                _waiting_ip_packets.erase(it);
            }
            //arp reply 
            if(recv_arp_msg.opcode == ARPMessage::OPCODE_REQUEST
            && recv_arp_msg.target_ip_address == _ip_address.ipv4_numeric()){
                EthernetFrame reply_frame;
                //set header field 
                EthernetHeader& reply_frame_header = reply_frame.header();
                reply_frame_header.type = EthernetHeader::TYPE_ARP;
                reply_frame_header.dst =  recv_arp_msg.sender_ethernet_address;
                reply_frame_header.src = _ethernet_address;
                
                //set payload
                ARPMessage reply_arp_msg;
                reply_arp_msg.opcode = ARPMessage::OPCODE_REPLY;
                reply_arp_msg.sender_ethernet_address = _ethernet_address;
                reply_arp_msg.sender_ip_address = _ip_address.ipv4_numeric();
                reply_arp_msg.target_ethernet_address =  recv_arp_msg.sender_ethernet_address;
                reply_arp_msg.target_ip_address = recv_arp_msg.sender_ip_address;
                
                reply_frame.payload() = reply_arp_msg.serialize();
                _frames_out.push(reply_frame);
            
            }
            
        }
    }
    
    return {};
}

//! \param[in] ms_since_last_tick the number of milliseconds since the last call to this method
void NetworkInterface::tick(const size_t ms_since_last_tick) { 
    
   auto it = _arp_table.begin();
   while(it != _arp_table.end()){
     size_t& remain_time = it->second.expire;
     if(remain_time < ms_since_last_tick){
        it = _arp_table.erase(it);
     }else{
       remain_time -= ms_since_last_tick;
       ++it;
     }
   }
   
   for(auto& item : _waiting_ip_packets){
       size_t& remain_time = item.second.second;
       if(remain_time < ms_since_last_tick){
          remain_time = 0;
       }else{
          remain_time -= ms_since_last_tick;
       }
   }
}
