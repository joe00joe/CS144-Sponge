 #include "tcp_sender.hh"

#include "tcp_config.hh"

#include <random>

// Dummy implementation of a TCP sender

// For Lab 3, please replace with a real implementation that passes the
// automated checks run by `make check_lab3`.

template <typename... Targs>
void DUMMY_CODE(Targs &&... /* unused */) {}

using namespace std;

//! \param[in] capacity the capacity of the outgoing byte stream
//! \param[in] retx_timeout the initial amount of time to wait before retransmitting the oldest outstanding segment
//! \param[in] fixed_isn the Initial Sequence Number to use, if set (otherwise uses a random ISN)
TCPSender::TCPSender(const size_t capacity, const uint16_t retx_timeout, const std::optional<WrappingInt32> fixed_isn)
    : _isn(fixed_isn.value_or(WrappingInt32{random_device()()}))
    , _initial_retransmission_timeout{retx_timeout}
    , _stream(capacity) {
        _retransmission_timeout = _initial_retransmission_timeout;
    }

uint64_t TCPSender::bytes_in_flight() const { return _bytes_in_flight; }

void TCPSender::fill_window() {
    
    if(_next_seqno == 0){
        TCPSegment segment;
        TCPHeader & header = segment.header();
        header.syn = true;
        header.seqno = _isn;
        _segments_out.push(segment);
        _flighting_segs.push_back({_next_seqno, segment});
        _retransmission_timer.start(_retransmission_timeout);
        _next_seqno  = 1;
        _bytes_in_flight = 1;
        
    }else{
        if(_next_seqno > _bytes_in_flight){
            size_t total_len = 0;
            size_t len;
            uint64_t wnd = _window_size != 0 ? _window_size : 1;
            do{
                TCPSegment segment;
                TCPHeader & header = segment.header();
                Buffer & payload  = segment.payload();
                size_t bytes_read = std::min(wnd - _bytes_in_flight, TCPConfig::MAX_PAYLOAD_SIZE);
                string data = stream_in().read(bytes_read);
                payload = std::move(data);
                header.seqno = wrap(_next_seqno, _isn);
                if(stream_in().eof() && _next_seqno  < stream_in().bytes_written() + 2){
                    if(payload.size() + 1 <=  wnd - _bytes_in_flight){
                        header.fin = true;
                    }
                    
                }
                
                len  = segment.length_in_sequence_space();
                total_len += len;
                if(len != 0){
                    _segments_out.push(segment);
                    _flighting_segs.push_back({_next_seqno, segment});
                }
                _next_seqno += len;
                _bytes_in_flight += len; 
                
            }while(len != 0);
            
            if(total_len != 0 && !_retransmission_timer.started()){
                 _retransmission_timer.start(_retransmission_timeout);
            }
           
        }
    }
    
}

//! \param ackno The remote receiver's ackno (acknowledgment number)
//! \param window_size The remote receiver's advertised window size
void TCPSender::ack_received(const WrappingInt32 ackno, const uint16_t window_size) {
    uint64_t absolute_ackno = unwrap(ackno, _isn, _next_seqno - _bytes_in_flight);
    if(absolute_ackno < _next_seqno - _bytes_in_flight || absolute_ackno > _next_seqno) return;
   
    // if(absolute_ackno == 1){
    //     _window_size = wnd;
    //     _bytes_in_flight -= 1;
    //     return;
    // }
    // if(absolute_ackno <= _next_seqno - _bytes_in_flight || absolute_ackno > _next_seqno) return;
    // size_t size_ack = 0;
    // if(stream_in().eof()){
    //     uint64_t seqno_fin_ack = stream_in().bytes_written() + 2;
    //     if(absolute_ackno  == seqno_fin_ack) size_ack += 1;
    // }
    size_t size_ack = 0;
    auto it = _flighting_segs.begin();
    while(it != _flighting_segs.end()){
       uint64_t seqno = it->absolute_seqno;
       uint64_t size = it->seg.length_in_sequence_space();
       if( seqno + size > absolute_ackno) break;
       size_ack += size;
       it = _flighting_segs.erase(it);

    }
    //_window_size = wnd;
    _bytes_in_flight -= size_ack;
    uint16_t wnd = window_size;
    if(size_ack != 0 || wnd > _window_size){
       _window_size = wnd;
    }

    
    if(size_ack != 0){
        _retransmission_timeout = _initial_retransmission_timeout;
        _consecutive_retransmissions = 0;
        if(!_flighting_segs.empty()){
            _retransmission_timer.start(_retransmission_timeout);
        }else{
            _retransmission_timer.stop();
        }
    }
    
    
}

//! \param[in] ms_since_last_tick the number of milliseconds since the last call to this method
void TCPSender::tick(const size_t ms_since_last_tick) { 
    if(_retransmission_timer.started()){
        _retransmission_timer.decrease_time(ms_since_last_tick);
        if(_retransmission_timer.expired()){
            auto front_seg = _flighting_segs.front().seg;
            _segments_out.push(front_seg);
            if(_window_size != 0){
                _consecutive_retransmissions += 1;
               _retransmission_timeout *= 2 ;
            }
            _retransmission_timer.start(_retransmission_timeout);
        }
    }
 }

unsigned int TCPSender::consecutive_retransmissions() const { return _consecutive_retransmissions; }

void TCPSender::send_empty_segment() {
     TCPSegment empty_seg;
     TCPHeader&  header = empty_seg.header();
     header.seqno = wrap(_next_seqno, _isn);
     _segments_out.push(empty_seg);
}


void Timer::decrease_time(const size_t ms_since_last_tick){
    if(!_started) return;
    if(_remaine_time <= ms_since_last_tick){
        _remaine_time = 0;
    }else{
        _remaine_time -= ms_since_last_tick;
    }
    
}

void Timer::start(size_t timeout_ms){
    _started = true;
    _remaine_time = timeout_ms;
}

void Timer::stop(){
    _started = false;
}

bool Timer::started(){ return _started;}
bool Timer::expired(){ return _started && _remaine_time == 0;}
