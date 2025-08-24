#include "tcp_connection.hh"

#include <iostream>

// Dummy implementation of a TCP connection

// For Lab 4, please replace with a real implementation that passes the
// automated checks run by `make check`.

template <typename... Targs>
void DUMMY_CODE(Targs &&... /* unused */) {}

using namespace std;

size_t TCPConnection::remaining_outbound_capacity() const { return _sender.stream_in().remaining_capacity(); }

size_t TCPConnection::bytes_in_flight() const { return _sender.bytes_in_flight(); }

size_t TCPConnection::unassembled_bytes() const { return _receiver.unassembled_bytes(); }

size_t TCPConnection::time_since_last_segment_received() const { return _time - _time_last_segment_received; }

void TCPConnection::segment_received(const TCPSegment &seg) { 

   //std::cerr << "recv segment's header: " << seg.header().to_string()<< endl; 
   _time_last_segment_received = _time;
   const TCPHeader& header  = seg.header();
   if(header.rst) {
     _active = false;
     _linger_after_streams_finish = false;
     _receiver.stream_out().set_error();
     _sender.stream_in().set_error();
     return;
   }
   
   if(header.syn ){
    
   
     if(state() == TCPState{TCPState::State::SYN_SENT}){
        _sender.send_empty_segment();
        // SYN_SENT --> SYN_RECV
        if(!header.ack){
           //TCPSegment& syn_ack_seg = _sender.segments_out().front();
           //syn_ack_seg.header().syn = true;   
        }
     }
     if(state() == TCPState{TCPState::State::LISTEN}){
       _sender.fill_window(); //LISTEN --> SYN_RECV
     }
   }else if(seg.length_in_sequence_space() != 0){ //recv data or fin
     _sender.fill_window();
     if(_sender.segments_out().empty()){
        _sender.send_empty_segment();
     }
   }

   _receiver.segment_received(seg);
   if(header.ack){
   
    _sender.ack_received(header.ackno, header.win);
    if(TCPState::state_summary(_receiver) == TCPReceiverStateSummary::FIN_RECV
        && TCPState::state_summary(_sender) ==TCPSenderStateSummary::FIN_ACKED
        && _linger_after_streams_finish == false){
          _active = false; //LAST_ACK --> ClOSED
    }

    // if(state() == TCPState{TCPState::State::ESTABLISHED}){
    //   _sender.fill_window();
    // }
       if(TCPState::state_summary(_sender) == TCPSenderStateSummary::SYN_ACKED){
         _sender.fill_window();
       }
   }   
   attach_with_win_ack();      

   // Set the flag on the end that doesn't need to wrap around
   if(_receiver.stream_out().input_ended() && !_sender.stream_in().input_ended()){
    _linger_after_streams_finish  = false;
   }

   if(_receiver.ackno().has_value() && (seg.length_in_sequence_space() == 0) 
      &&  header.seqno == _receiver.ackno().value() - 1 ){
        _sender.send_empty_segment();
        attach_with_win_ack();
   }
    
}

bool TCPConnection::active() const { return _active; }

size_t TCPConnection::write(const string &data) {
   size_t size  = _sender.stream_in().write(data);
   _sender.fill_window(); 
   attach_with_win_ack();
   return size;
    
}

void TCPConnection::send_rst_segment(){ 
        _sender.send_empty_segment();
        TCPSegment& rst_seg = _sender.segments_out().front();
        rst_seg.header().rst = true;
        _segments_out.push(rst_seg);
        _sender.segments_out().pop();
}

//! \param[in] ms_since_last_tick number of milliseconds since the last call to this method
void TCPConnection::tick(const size_t ms_since_last_tick) { 
    _time += ms_since_last_tick;
    _sender.tick(ms_since_last_tick);
    attach_with_win_ack();
    if(_sender.consecutive_retransmissions() > TCPConfig::MAX_RETX_ATTEMPTS){
        _active = false;
        _linger_after_streams_finish = false;
        _sender.stream_in().set_error();
        _receiver.stream_out().set_error();
        //clear
        while (!_segments_out.empty()) {
            _segments_out.pop();
        }
        send_rst_segment();
    }
    
    if(state() == TCPState{TCPState::State::TIME_WAIT}){
        if(time_since_last_segment_received() >= 10 * _cfg.rt_timeout){
            _linger_after_streams_finish = false;
            _active = false;
        }
    }
    
    
}

void TCPConnection::end_input_stream() {
   _sender.stream_in().end_input();
   _sender.fill_window();
    attach_with_win_ack();
}

void TCPConnection::connect() {
    _sender.fill_window(); //send syn segment
    _active = true;
    attach_with_win_ack();
}

 void TCPConnection::attach_with_win_ack(){
    while(!_sender.segments_out().empty()){
       TCPSegment& seg = _sender.segments_out().front();
       TCPHeader& header  = seg.header();
       size_t wnd = _receiver.window_size();
       header.win = wnd;
       if(TCPState::state_summary(_receiver) ==TCPReceiverStateSummary::SYN_RECV
          || TCPState::state_summary(_receiver) == TCPReceiverStateSummary::FIN_RECV){
         header.ack = true;
         header.ackno = _receiver.ackno().value();
       }
       //std::cerr << "sent segment's header: " << seg.header().to_string()<< endl; 
       _segments_out.push(seg);
       _sender.segments_out().pop();
    }
 }
    

TCPConnection::~TCPConnection() {
    try {
        if (active()) {
            cerr << "Warning: Unclean shutdown of TCPConnection\n";
            
            // Your code here: need to send a RST segment to the peer
            send_rst_segment();
        }
    } catch (const exception &e) {
        std::cerr << "Exception destructing TCP FSM: " << e.what() << std::endl;
    }
}
