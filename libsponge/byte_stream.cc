#include "byte_stream.hh"

// Dummy implementation of a flow-controlled in-memory byte stream.

// For Lab 0, please replace with a real implementation that passes the
// automated checks run by `make check_lab0`.

// You will need to add private members to the class declaration in `byte_stream.hh`

template <typename... Targs>
void DUMMY_CODE(Targs &&... /* unused */) {}

using namespace std;

ByteStream::ByteStream(const size_t capacity) : buffer_(capacity), 
                                                head_(0), tail_(0),
                                                count_(0), capacity_(capacity), 
                                                input_ended_(false),
                                                bytes_written_(0),bytes_read_(0){ }

size_t ByteStream::write(const string &data) {
    if (data.empty()) return 0;

    
    // 计算可写入的最大字符数
    size_t writeable = capacity_ - count_;
    if (writeable == 0) return 0;
    
    size_t to_write = std::min(writeable, data.size());
    
    // 分两段写入（如果需要）
    size_t first_segment = std::min(to_write, capacity_ - tail_);
    std::copy(data.begin(), data.begin() + first_segment, buffer_.begin() + tail_);
    
    if (to_write > first_segment) {
        std::copy(data.begin() + first_segment, data.begin() + to_write, buffer_.begin());
    }
    
    // 更新队尾指针和元素数量
    tail_ = (tail_ + to_write) % capacity_;
    count_ += to_write;
    bytes_written_ += to_write;
    
    return to_write;
}

//! \param[in] len bytes will be copied from the output side of the buffer
string ByteStream::peek_output(const size_t len) const {
    if (len == 0 || count_ == 0) return "";
        
    // 确定要读取的字符数
    size_t to_read = std::min(len, count_);
    std::string result;
    // result.reserve(to_read);
    
    // 分两段读取（如果需要）
    size_t first_segment = std::min(to_read, capacity_ - head_);
    result.append(buffer_.begin() + head_, buffer_.begin() + head_ + first_segment);
    
    if (to_read > first_segment) {
        size_t second_segment = to_read - first_segment;
        result.append(buffer_.begin(), buffer_.begin() + second_segment);
    }

    return result;
}

//! \param[in] len bytes will be removed from the output side of the buffer
void ByteStream::pop_output(const size_t len) { 
     if (len == 0 || count_ == 0) return ;
        
    // 确定要pop的字符数
    size_t to_pop = std::min(len, count_);
    // 更新队头指针和元素数量
    head_ = (head_ + to_pop) % capacity_;
    count_ -= to_pop;
    bytes_read_ += to_pop;
}

//! Read (i.e., copy and then pop) the next "len" bytes of the stream
//! \param[in] len bytes will be popped and returned
//! \returns a string
std::string ByteStream::read(const size_t len) {
        
        if (len == 0 || count_ == 0) return "";
        
        // 确定要读取的字符数
        size_t to_read = std::min(len, count_);
        std::string result;
        // result.reserve(to_read);
        
        // 分两段读取（如果需要）
        size_t first_segment = std::min(to_read, capacity_ - head_);
        result.append(buffer_.begin() + head_, buffer_.begin() + head_ + first_segment);
        
        if (to_read > first_segment) {
            size_t second_segment = to_read - first_segment;
            result.append(buffer_.begin(), buffer_.begin() + second_segment);
        }
        
        // 更新队头指针和元素数量
        head_ = (head_ + to_read) % capacity_;
        count_ -= to_read;
        bytes_read_ += to_read;
        
        return result;
}

void ByteStream::end_input() { input_ended_ = true;}

bool ByteStream::input_ended() const { return  input_ended_; }

size_t ByteStream::buffer_size() const { return count_; }

bool ByteStream::buffer_empty() const { return count_ == 0; }

bool ByteStream::eof() const { return input_ended_ && buffer_size() == 0; }

size_t ByteStream::bytes_written() const { return bytes_written_; }

size_t ByteStream::bytes_read() const { return bytes_read_; }

size_t ByteStream::remaining_capacity() const { return capacity_ - count_; }
