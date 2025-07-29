#include "stream_reassembler.hh"

// Dummy implementation of a stream reassembler.

// For Lab 1, please replace with a real implementation that passes the
// automated checks run by `make check_lab1`.

// You will need to add private members to the class declaration in `stream_reassembler.hh`

template <typename... Targs>
void DUMMY_CODE(Targs &&... /* unused */) {}

using namespace std;

StreamReassembler::StreamReassembler(const size_t capacity) : _parts(),_unassembled_bytes(0),_eof(false), _eof_index(0),
                                                             _output(capacity), _capacity(capacity) {}

//! \details This function accepts a substring (aka a segment) of bytes,
//! possibly out-of-order, from the logical stream, and assembles any newly
//! contiguous substrings and writes them into the output stream in order.
void StreamReassembler::push_substring(const string &data, const size_t index, const bool eof) {
    
    string new_data = data;
    size_t new_start = index, new_end = index + data.length();
    if(eof){
        _eof =eof;
        _eof_index = new_end;
    } 
    if(new_start == new_end){
        if(_eof && new_end == first_unassembled()) _output.end_input();
        return;
    }
    size_t  _first_unassembled= first_unassembled();
    size_t _first_unacceptable  = first_unacceptable();
    
    if(new_end <= _first_unassembled || new_start >= _first_unacceptable) {
      return;
    }
    if(new_start < _first_unassembled){
         new_data = new_data.substr(_first_unassembled - new_start);
         new_start = _first_unassembled;
    }
    
  
    if(new_end > _first_unacceptable){
        new_data = new_data.substr(0, _first_unacceptable - new_start);
        new_end = _first_unacceptable;
    }
    auto it = _parts.begin();
    while(it != _parts.end()){
        size_t cur_start = it->first;
        string cur_part = it->second;
        size_t cur_end = cur_start + cur_part.length();
        if(new_end < cur_start) break;
        if(! (new_start > cur_end)){
            //overlap
            size_t min_start = min(new_start, cur_start);
            size_t max_end = max(new_end, cur_end);
            string merge_part(max_end - min_start, '\0');
            merge_part.replace(cur_start - min_start, cur_part.length(), cur_part);
            merge_part.replace(new_start - min_start, new_data.length(), new_data);
            new_data = merge_part;
            new_start = min_start;
            new_end = max_end;
            it = _parts.erase(it);
            _unassembled_bytes -= cur_part.length();
        }else{
            ++it;
        }
    }
    _parts[new_start] = new_data;
    _unassembled_bytes += new_data.length();
    if(!_parts.empty()){
        auto first_ele = _parts.begin();
        if(first_ele->first == _first_unassembled){
            _output.write(first_ele->second);
            _unassembled_bytes -= first_ele->second.length();
            _parts.erase(first_ele);
            if(_eof && first_unassembled() == _eof_index) _output.end_input();
        }
    }
   
    
    
}

size_t StreamReassembler::unassembled_bytes() const { return _unassembled_bytes; }

bool StreamReassembler::empty() const { return _unassembled_bytes == 0; }

size_t StreamReassembler::first_unassembled() const { return _output.bytes_read() + _output.buffer_size();}

size_t StreamReassembler::first_unacceptable() const { return  _output.bytes_read() + _capacity;}
