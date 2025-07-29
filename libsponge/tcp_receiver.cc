#include "tcp_receiver.hh"

// Dummy implementation of a TCP receiver

// For Lab 2, please replace with a real implementation that passes the
// automated checks run by `make check_lab2`.

template <typename... Targs>
void DUMMY_CODE(Targs &&... /* unused */) {}

using namespace std;

void TCPReceiver::segment_received(const TCPSegment &seg) {
    TCPHeader head = seg.header();
    if(!_syned && head.syn){
        _syned = true;
        _isn = head.seqno;
    }
    std::string data = seg.payload().copy();
    uint64_t checkpoint = _reassembler.first_unassembled() + 1;
    if(_syned){
        if(head.syn &&  head.seqno != _isn) return; //repeat syn!
        if(head.syn ){
            _reassembler.push_substring(data, 0, head.fin);
        }else{
            _reassembler.push_substring(data,unwrap(head.seqno, _isn, checkpoint) - 1, head.fin ); 
        }
        
    }
   
    
}



optional<WrappingInt32> TCPReceiver::ackno() const { 
    if(_syned){
        int fin = _reassembler.stream_out().input_ended() ? 1 : 0;
        return wrap(_reassembler.first_unassembled() + 1 + fin, _isn);
    }
    return std::nullopt;
}


size_t TCPReceiver::window_size() const {
     return _reassembler.first_unacceptable() - _reassembler.first_unassembled(); }
