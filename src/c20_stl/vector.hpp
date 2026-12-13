#ifndef C20_STL_VECTOR_HPP
#define C20_STL_VECTOR_HPP
#include <cstddef>
#include <initializer_list>
#include <stdexcept>
#include <limits>
#include <type_traits>
#include <c20_stl/memory.hpp>
#include <c20_stl/util.hpp>

namespace c20_stl{

template <typename T>
class vector{
public:

    using allocator_type = allocator<T>;

    using value_type = typename allocator_type::value_type;
    using size_type = typename allocator_type::size_type;
    using difference_type = typename allocator_type::difference_type;
    using pointer = typename allocator_type::pointer;
    using const_pointer = typename allocator_type::const_pointer;
    using reference = typename allocator_type::reference;
    using const_reference = typename allocator_type::const_reference;

    using iterator = pointer;
    using const_iterator = const_pointer;

    // 默认构造
    vector() noexcept : allocator_(), start_(nullptr) , finish_(nullptr), end_of_storage_(nullptr) {}

    vector(std::initializer_list<T> values)
    : allocator_(),
      start_(nullptr),
      finish_(nullptr),
      end_of_storage_(nullptr)
    {
      if (values.size() == 0) {
        return;
      }

      start_ = allocator_.allocate(values.size());
      finish_ = start_;
      end_of_storage_ = start_ + values.size();

      try{
        for(const auto& value : values){
            construct_at(finish_, value);
            ++finish_;
        }
      }catch(...){
        while(finish_ != start_){
            --finish_;
            destroy_at(finish_);

        }
        allocator_.deallocate(start_, values.size());
        start_ = nullptr;
        finish_ = nullptr;
        end_of_storage_ = nullptr;

        throw;
      }

    }

    // 填充构造
    vector(size_type count, const T& other)
    : allocator_(),
      start_(nullptr),
      finish_(nullptr),
      end_of_storage_(nullptr)
    {
        if(count == 0) {
            return;
        }
        // 分配内存
        start_ = allocator_.allocate(count);
        end_of_storage_ = start_ + count;
        finish_ = start_;

        try{
            for(size_type i = 0; i < count; ++i){
                construct_at(finish_, other);
                ++finish_;
            }
        } catch(...){
            while(finish_ != start_){
                --finish_;
                destroy_at(finish_);
            }
            allocator_.deallocate(start_, count);

            start_ = nullptr;
            finish_ = nullptr;
            end_of_storage_ = nullptr;
            throw;
        }
    }

    // 移动构造
    vector(vector&& other) noexcept : vector() {
        swap(other);
    }

    // 拷贝构造
    vector(const vector& other) : vector() {
        if(other.empty()){
            return;
        }

        this->start_ = allocator_.allocate(other.size());
        this->finish_ = start_;
        this->end_of_storage_ = start_ + other.size();

        try{
            for(const auto& val : other){
                construct_at(finish_, val);
                ++finish_;
            }
        }
        catch(...){
            while(finish_ != start_){
                --finish_;
                destroy_at(finish_);
            }
            allocator_.deallocate(start_, other.size());

            start_ = nullptr;
            finish_ = nullptr;
            end_of_storage_ = nullptr;
            throw;
        }
    }

    vector& operator=(const vector& other){
        vector tmp(other);
        swap(tmp);
        return *this;
    }

    vector& operator=(vector&& other) noexcept{
        vector tmp(c20_stl::move(other));
        swap(tmp);
        return *this;
    }

    void swap(vector& other) noexcept{
        c20_stl::swap(start_, other.start_);
        c20_stl::swap(finish_, other.finish_);
        c20_stl::swap(end_of_storage_ ,other.end_of_storage_);
    }

    // 析构
    ~vector() noexcept {
        pointer current_ = start_;
        while(current_ != finish_){
            destroy_at(current_);
            ++current_;
        }

        if(start_ != nullptr){
            allocator_.deallocate(start_, capacity());
        }
    }

    bool empty() const noexcept {
        return start_ == finish_;
    }

    size_type size() const noexcept {
        return start_ == nullptr
             ? 0
             : static_cast<size_type>(finish_ - start_);
    }

    size_type capacity() const noexcept {
        return start_ == nullptr
             ? 0
             : static_cast<size_type>(end_of_storage_ - start_);
    }

    pointer data() noexcept{
        return start_;
    }

    const_pointer data() const noexcept{
        return start_;
    }

    reference operator[](size_type pos) noexcept {
        return *(start_ + pos);
    }

    const_reference operator[](size_type pos) const noexcept{
        return *(start_ + pos);
    }

    reference front() noexcept{
        return *start_;
    }

    const_reference front() const noexcept {
        return *start_;
    }

    reference back() noexcept{
        return *(finish_ - 1);
    }

    const_reference back() const noexcept {
        return *(finish_ - 1);
    }

    reference at(size_type pos){
        if (pos >= size()) {
            throw std::out_of_range("vector::at: index out of range");
        }
        return this->start_[pos];
    }

    const_reference at(size_type pos) const {
        if (pos >= size()) {
            throw std::out_of_range("vector::at: index out of range");
        }
        return this->start_[pos];
    }

    iterator begin() noexcept {
        return start_;
    }

    const_iterator begin() const noexcept{
        return start_;
    }

    iterator end() noexcept {
        return finish_;
    }

    const_iterator end() const noexcept{
        return finish_;
    }

    const_iterator cbegin() const noexcept{
        return start_;
    }

    const_iterator cend() const noexcept{
        return finish_;
    }

    size_type max_size() const noexcept{
        return std::numeric_limits<size_type>::max() / sizeof(T);
    }

    void reserve(size_type new_cap){
        if(new_cap > max_size()){
            throw std::length_error("vector::reserve: capacity too large");
        }
        if(new_cap <= capacity()){
            return;
        }
        if(new_cap > capacity()){
            // 保存旧状态
            const size_type old_size = size();
            const size_type old_capacity = capacity();
            pointer old_start_ = start_;
            pointer old_finish_ = finish_;

            auto new_start_ = allocator_.allocate(new_cap);
            auto new_finish_ = new_start_;


            try{
                for(size_type i = 0; i < old_size; ++i){
                    // 判断一下是否支持移动构造
                    if constexpr(std::is_nothrow_move_constructible_v<T>||!std::is_copy_constructible_v<T>){
                        construct_at(new_finish_, c20_stl::move(old_start_[i]));
                    }
                    else{
                        construct_at(new_finish_, old_start_[i]);
                    }
                    ++new_finish_;
                }
            }
            catch(...){
                while(new_finish_ != new_start_){
                    --new_finish_;
                    destroy_at(new_finish_);
                }
                allocator_.deallocate(new_start_, new_cap);
                throw;
            }

            while(old_finish_ != old_start_){
                --old_finish_;
                destroy_at(old_finish_);
            }

            if(old_start_ != nullptr){
                allocator_.deallocate(old_start_, old_capacity);
            }

            start_ = new_start_;
            finish_ = new_finish_;
            end_of_storage_ = new_start_ + new_cap;
        }
    }

    void push_back(const T& value){
        if(size() == capacity()){
            if(size() == max_size()){
                throw std::length_error("vector::push_back: size reached max_size");
            }
            reserve(recommend_capacity(size() + 1));
        }
        construct_at(finish_, value);
        ++finish_;
    }

    void push_back(T&& value){
        if(size() == capacity()){
            if(size() == max_size()){
                throw std::length_error("vector::push_back: size reached max_size");
            }
            reserve(recommend_capacity(size() + 1));
        }
        construct_at(finish_, std::move(value));
        ++finish_;
    }

    template <typename... Args>
    reference emplace_back(Args&&... args){
        if(size() < capacity()){
            construct_at(finish_, c20_stl::forward<Args>(args)...);
            ++finish_;
            return back();
        }

        if(size() == max_size()){
            throw std::length_error("vector::emplace_back: size reached max_size");
        }

        const size_type old_size = size();
        const size_type old_capacity = capacity();
        const size_type new_capacity = recommend_capacity(old_size + 1);
        pointer old_start = start_;
        pointer old_finish = finish_;

        pointer new_start = allocator_.allocate(new_capacity);
        pointer new_prefix_finish = new_start;
        pointer new_tail = new_start + old_size;

        // 先构造新尾部，保证引用旧元素的 args 在构造期间仍然有效。
        try{
            construct_at(new_tail, c20_stl::forward<Args>(args)...);
        }
        catch(...){
            allocator_.deallocate(new_start, new_capacity);
            throw;
        }

        // 再迁移旧前缀；两段已构造区间分别回滚，避免析构未构造的空位。
        try{
            for(size_type i = 0; i < old_size; ++i){
                if constexpr(std::is_nothrow_move_constructible_v<T> ||
                             !std::is_copy_constructible_v<T>){
                    construct_at(new_prefix_finish, c20_stl::move(old_start[i]));
                }
                else{
                    construct_at(new_prefix_finish, old_start[i]);
                }
                ++new_prefix_finish;
            }
        }
        catch(...){
            while(new_prefix_finish != new_start){
                --new_prefix_finish;
                destroy_at(new_prefix_finish);
            }
            destroy_at(new_tail);
            allocator_.deallocate(new_start, new_capacity);
            throw;
        }

        while(old_finish != old_start){
            --old_finish;
            destroy_at(old_finish);
        }
        if(old_start != nullptr){
            allocator_.deallocate(old_start, old_capacity);
        }

        start_ = new_start;
        finish_ = new_tail + 1;
        end_of_storage_ = new_start + new_capacity;
        return back();
    }

    template <typename ...Args>
    iterator emplace(const_iterator pos, Args&&... args){
        const size_type old_capacity = capacity();
        const size_type old_size = size();
        const size_type index = pos == cend() ? old_size : (pos - cbegin());

        if(old_size < old_capacity){
            if(index == old_size){
                construct_at(finish_, c20_stl::forward<Args>(args)...);
                ++finish_;
                return finish_ - 1;
            }

            pointer insert_pos = start_ + index;
            T value_copy(c20_stl::forward<Args>(args)...);

            construct_at(finish_, c20_stl::move(*(finish_ - 1)));
            try{
                for(pointer p = finish_ - 1; p != insert_pos; --p){
                    *p = c20_stl::move(*(p - 1));
                }
                *insert_pos = c20_stl::move(value_copy);
            }catch(...){
                destroy_at(finish_);
                throw;
            }

            ++finish_;
            return insert_pos;
        }

        if(old_size == max_size()){
            throw std::length_error("vector::insert: size reached max_size");
        }

        const size_type new_capacity = recommend_capacity(old_size + 1);
        pointer old_start = start_;
        pointer old_finish = finish_;

        pointer new_start = allocator_.allocate(new_capacity);
        pointer new_inserted = new_start + index;
        pointer new_prefix_finish = new_start;
        pointer new_suffix = new_inserted + 1;
        pointer new_suffix_finish = new_suffix;

        // 先保存新元素，避免 value 引用旧存储时在迁移过程中失效。
        try{
            construct_at(new_inserted, c20_stl::forward<Args>(args)...);
        }catch(...){
            allocator_.deallocate(new_start, new_capacity);
            throw;
        }

        try{
            for(size_type i = 0; i < index; ++i){
                if constexpr(std::is_nothrow_move_constructible_v<T> ||
                             !std::is_copy_constructible_v<T>){
                    construct_at(new_prefix_finish, c20_stl::move(old_start[i]));
                }
                else{
                    construct_at(new_prefix_finish, old_start[i]);
                }
                ++new_prefix_finish;
            }

            for(size_type i = index; i < old_size; ++i){
                if constexpr(std::is_nothrow_move_constructible_v<T> ||
                             !std::is_copy_constructible_v<T>){
                    construct_at(new_suffix_finish, c20_stl::move(old_start[i]));
                }
                else{
                    construct_at(new_suffix_finish, old_start[i]);
                }
                ++new_suffix_finish;
            }
        }catch(...){
            while(new_suffix_finish != new_suffix){
                --new_suffix_finish;
                destroy_at(new_suffix_finish);
            }
            while(new_prefix_finish != new_start){
                --new_prefix_finish;
                destroy_at(new_prefix_finish);
            }
            destroy_at(new_inserted);
            allocator_.deallocate(new_start, new_capacity);
            throw;
        }

        while(old_finish != old_start){
            --old_finish;
            destroy_at(old_finish);
        }
        if(old_start != nullptr){
            allocator_.deallocate(old_start, old_capacity);
        }

        start_ = new_start;
        finish_ = new_suffix_finish;
        end_of_storage_ = new_start + new_capacity;
        return new_inserted;
    }


    iterator insert(const_iterator pos, const T& value){
        return insert_one(pos, value);
    }

    iterator insert(const_iterator pos, T&& value){
        return insert_one(pos, c20_stl::move(value));
    }

    iterator insert(const_iterator pos, size_type count, const T& value){
        return insert_fill(pos, count, value);
    }

    template <typename InputIt>
        requires(!std::is_integral_v<InputIt>)
    iterator insert(const_iterator pos, InputIt first, InputIt last){
        return insert_range_impl(pos, first, last);
    }


    void pop_back(){
        --finish_;
        destroy_at(finish_);
    }

    void clear() noexcept{
        if(empty()) {
            return;
        }
        while(finish_ != start_){
            --finish_;
            destroy_at(finish_);
        }
    }

    void resize(size_type count){
        if(count > max_size()){
            throw std::length_error("vector::resize: size too large");
        }

        const size_type old_size = size();
        if(count < old_size){
            pointer new_finish_ = start_ + count;
            while(finish_ != new_finish_){
                --finish_;
                destroy_at(finish_);
            }
            return;
        }
        if(count == old_size){
            return;
        }

        if(count <= capacity()){
            pointer old_finish_ = finish_;
            try{
                for(size_type i = old_size; i < count; ++i){
                    construct_at(finish_);
                    ++finish_;
                }
            }
            catch(...){
                while(finish_ != old_finish_){
                    --finish_;
                    destroy_at(finish_);
                }
                throw;
            }
            return;
        }

        pointer new_start_ = allocator_.allocate(count);
        pointer new_finish_ = new_start_;
        pointer new_tail_ = new_start_ + old_size;
        pointer new_tail_finish_ = new_tail_;

        try{
            for(size_type i = old_size; i < count; ++i){
                construct_at(new_tail_finish_);
                ++new_tail_finish_;
            }
            for(size_type i = 0; i < old_size; ++i){
                if constexpr(std::is_nothrow_move_constructible_v<T>||!std::is_copy_constructible_v<T>){
                    construct_at(new_finish_, c20_stl::move(start_[i]));
                }
                else{
                    construct_at(new_finish_, start_[i]);
                }
                ++new_finish_;
            }
        }
        catch(...){
            while(new_finish_ != new_start_){
                --new_finish_;
                destroy_at(new_finish_);
            }
            while(new_tail_finish_ != new_tail_){
                --new_tail_finish_;
                destroy_at(new_tail_finish_);
            }
            allocator_.deallocate(new_start_, count);
            throw;
        }

        pointer old_start_ = start_;
        pointer old_finish_ = finish_;
        const size_type old_capacity = capacity();

        while(old_finish_ != old_start_){
            --old_finish_;
            destroy_at(old_finish_);
        }
        if(old_start_ != nullptr){
            allocator_.deallocate(old_start_, old_capacity);
        }

        start_ = new_start_;
        finish_ = new_tail_finish_;
        end_of_storage_ = new_start_ + count;
    }

    void resize(size_type count, const T& value){
        if(count > max_size()){
            throw std::length_error("vector::resize: size too large");
        }
        const size_type old_size = size();
        if(count < old_size){
            pointer new_finish_ = start_ + count;
            while(finish_ != new_finish_){
                --finish_;
                destroy_at(finish_);
            }
            return;
        }
        if(count == size()){
            return;
        }

        if(count <= capacity()){
            pointer old_finish_ = finish_;
            try{
                for(size_type i = old_size; i< count; ++i){
                    construct_at(finish_, value);
                    ++finish_;
                }
            }catch(...){
                while(finish_ != old_finish_){
                    --finish_;
                    destroy_at(finish_);
                }
                throw;
            }
            return;
        }

        pointer new_start_ = allocator_.allocate(count);
        pointer new_finish_ = new_start_;
        pointer new_tail_ = new_start_ + old_size;
        pointer new_tail_finish_ = new_tail_;

        try{
            for(size_type i = old_size; i < count; ++i){
                construct_at(new_tail_finish_, value);
                ++new_tail_finish_;
            }
            for(size_type i = 0; i<old_size; ++i){
                if constexpr(std::is_nothrow_move_constructible_v<T>||!std::is_copy_constructible_v<T>){
                    construct_at(new_finish_, std::move(*(start_ + i)));
                }else{
                    construct_at(new_finish_, *(start_ + i));
                }
                ++new_finish_;
            }
        }catch(...){
            while(new_finish_ != new_start_){
                --new_finish_;
                destroy_at(new_finish_);
            }
            while(new_tail_finish_ != new_tail_){
                --new_tail_finish_;
                destroy_at(new_tail_finish_);
            }
            allocator_.deallocate(new_start_, count);
            throw;
        }

        pointer old_start_ = start_;
        pointer old_finish_ = finish_;
        const size_type old_capacity = capacity();

        while(old_finish_ != old_start_){
            --old_finish_;
            destroy_at(old_finish_);
        }
        if(old_start_ != nullptr){
            allocator_.deallocate(old_start_, old_capacity);
        }

        start_ = new_start_;
        finish_ = new_tail_finish_;
        end_of_storage_ = new_start_ + count;

    }

private:
    template<typename U>
    iterator insert_one(const_iterator pos, U&& value){
        const size_type old_size = size();
        const size_type old_capacity = capacity();
        const size_type index = pos == cend()
                              ? old_size
                              : static_cast<size_type>(pos - cbegin());

        if(old_size < old_capacity){
            if(index == old_size){
                construct_at(finish_, c20_stl::forward<U>(value));
                ++finish_;
                return finish_ - 1;
            }

            pointer insert_pos = start_ + index;
            T value_copy(c20_stl::forward<U>(value));

            construct_at(finish_, c20_stl::move(*(finish_ - 1)));
            try{
                for(pointer p = finish_ - 1; p != insert_pos; --p){
                    *p = c20_stl::move(*(p - 1));
                }
                *insert_pos = c20_stl::forward<U>(value_copy);
            }catch(...){
                destroy_at(finish_);
                throw;
            }

            ++finish_;
            return insert_pos;
        }

        if(old_size == max_size()){
            throw std::length_error("vector::insert: size reached max_size");
        }

        const size_type new_capacity = recommend_capacity(old_size + 1);
        pointer old_start = start_;
        pointer old_finish = finish_;

        pointer new_start = allocator_.allocate(new_capacity);
        pointer new_inserted = new_start + index;
        pointer new_prefix_finish = new_start;
        pointer new_suffix = new_inserted + 1;
        pointer new_suffix_finish = new_suffix;

        // 先保存新元素，避免 value 引用旧存储时在迁移过程中失效。
        try{
            construct_at(new_inserted, c20_stl::forward<U>(value));
        }catch(...){
            allocator_.deallocate(new_start, new_capacity);
            throw;
        }

        try{
            for(size_type i = 0; i < index; ++i){
                if constexpr(std::is_nothrow_move_constructible_v<T> ||
                             !std::is_copy_constructible_v<T>){
                    construct_at(new_prefix_finish, c20_stl::move(old_start[i]));
                }
                else{
                    construct_at(new_prefix_finish, old_start[i]);
                }
                ++new_prefix_finish;
            }

            for(size_type i = index; i < old_size; ++i){
                if constexpr(std::is_nothrow_move_constructible_v<T> ||
                             !std::is_copy_constructible_v<T>){
                    construct_at(new_suffix_finish, c20_stl::move(old_start[i]));
                }
                else{
                    construct_at(new_suffix_finish, old_start[i]);
                }
                ++new_suffix_finish;
            }
        }catch(...){
            while(new_suffix_finish != new_suffix){
                --new_suffix_finish;
                destroy_at(new_suffix_finish);
            }
            while(new_prefix_finish != new_start){
                --new_prefix_finish;
                destroy_at(new_prefix_finish);
            }
            destroy_at(new_inserted);
            allocator_.deallocate(new_start, new_capacity);
            throw;
        }

        while(old_finish != old_start){
            --old_finish;
            destroy_at(old_finish);
        }
        if(old_start != nullptr){
            allocator_.deallocate(old_start, old_capacity);
        }

        start_ = new_start;
        finish_ = new_suffix_finish;
        end_of_storage_ = new_start + new_capacity;
        return new_inserted;
    }

    template <typename U>
    iterator insert_fill(const_iterator pos, size_type count, const U& value){
        if(count == 0){
            return const_cast<iterator>(pos);
        }

        const size_type old_size = size();
        const size_type old_capacity = capacity();
        const size_type index = pos == cend() ? old_size : (pos - cbegin());
        if(count > max_size() - old_size){
            throw std::length_error("vector::insert: size reached max_size");
        }

        if(old_size + count <= old_capacity){
            // 插在尾部。
            if(index == old_size){
                pointer old_finish = finish_;
                pointer new_finish = old_finish;
                try{
                    for(size_type i = 0; i < count; ++i){
                        construct_at(new_finish, value);
                        ++new_finish;
                    }
                }catch(...){
                    while(new_finish != old_finish){
                        --new_finish;
                        destroy_at(new_finish);
                    }
                    throw;
                }
                finish_ = new_finish;
                return old_finish;
            }

            pointer insert_pos = start_ + index;
            pointer old_finish = finish_;
            const size_type suffix_length = old_size - index;

            // 搬移前保护参数，防止自引用在后续操作中被覆盖。
            T value_copy(value);

            if(suffix_length > count){
                // 先把最后 count 个旧元素构造到裸内存中。
                pointer raw_finish = old_finish;
                try{
                    for(size_type i = 0; i < count; ++i){
                        construct_at(raw_finish,
                                     c20_stl::move(*(old_finish - count + i)));
                        ++raw_finish;
                    }

                    // 其余旧后缀从后向前移动赋值，目标都是活对象。
                    pointer p = old_finish - count;
                    while(p != insert_pos){
                        --p;
                        *(p + count) = c20_stl::move(*p);
                    }

                    // 插入区域此时也全是活对象，只能赋值。
                    for(size_type i = 0; i < count; ++i){
                        *(insert_pos + i) = value_copy;
                    }
                }catch(...){
                    while(raw_finish != old_finish){
                        --raw_finish;
                        destroy_at(raw_finish);
                    }
                    throw;
                }

                finish_ = raw_finish;
                return insert_pos;
            }

            // 后缀不超过 count：新后缀和新增 value 分别位于两段裸内存。
            pointer new_suffix_begin = insert_pos + count;
            pointer new_suffix_finish = new_suffix_begin;
            pointer new_values_begin = old_finish;
            pointer new_values_finish = new_values_begin;

            try{
                for(pointer p = insert_pos; p != old_finish; ++p){
                    construct_at(new_suffix_finish, c20_stl::move(*p));
                    ++new_suffix_finish;
                }

                for(size_type i = 0; i < count - suffix_length; ++i){
                    construct_at(new_values_finish, value_copy);
                    ++new_values_finish;
                }

                // 原插入区域仍是活对象，使用赋值而不是重复构造。
                for(pointer p = insert_pos; p != old_finish; ++p){
                    *p = value_copy;
                }
            }catch(...){
                while(new_values_finish != new_values_begin){
                    --new_values_finish;
                    destroy_at(new_values_finish);
                }
                while(new_suffix_finish != new_suffix_begin){
                    --new_suffix_finish;
                    destroy_at(new_suffix_finish);
                }
                throw;
            }

            finish_ = old_finish + count;
            return insert_pos;
        }

        // 重新分配：先保护插入值，再构造新区间、旧前缀和旧后缀。
        T value_copy(value);
        const size_type required_capacity = old_size + count;
        const size_type recommended_capacity = recommend_capacity(required_capacity);
        const size_type new_capacity = recommended_capacity < required_capacity
                                     ? required_capacity
                                     : recommended_capacity;

        pointer old_start = start_;
        pointer old_finish = finish_;
        pointer new_start = allocator_.allocate(new_capacity);
        pointer new_inserted = new_start + index;
        pointer new_prefix_finish = new_start;
        pointer new_values_finish = new_inserted;
        pointer new_suffix = new_inserted + count;
        pointer new_suffix_finish = new_suffix;

        try{
            for(size_type i = 0; i < count; ++i){
                construct_at(new_values_finish, value_copy);
                ++new_values_finish;
            }

            for(size_type i = 0; i < index; ++i){
                if constexpr(std::is_nothrow_move_constructible_v<T> ||
                             !std::is_copy_constructible_v<T>){
                    construct_at(new_prefix_finish, c20_stl::move(old_start[i]));
                }
                else{
                    construct_at(new_prefix_finish, old_start[i]);
                }
                ++new_prefix_finish;
            }

            for(size_type i = index; i < old_size; ++i){
                if constexpr(std::is_nothrow_move_constructible_v<T> ||
                             !std::is_copy_constructible_v<T>){
                    construct_at(new_suffix_finish, c20_stl::move(old_start[i]));
                }
                else{
                    construct_at(new_suffix_finish, old_start[i]);
                }
                ++new_suffix_finish;
            }
        }catch(...){
            while(new_suffix_finish != new_suffix){
                --new_suffix_finish;
                destroy_at(new_suffix_finish);
            }
            while(new_values_finish != new_inserted){
                --new_values_finish;
                destroy_at(new_values_finish);
            }
            while(new_prefix_finish != new_start){
                --new_prefix_finish;
                destroy_at(new_prefix_finish);
            }
            allocator_.deallocate(new_start, new_capacity);
            throw;
        }

        while(old_finish != old_start){
            --old_finish;
            destroy_at(old_finish);
        }
        if(old_start != nullptr){
            allocator_.deallocate(old_start, old_capacity);
        }

        start_ = new_start;
        finish_ = new_suffix_finish;
        end_of_storage_ = new_start + new_capacity;
        return new_inserted;
    }

    template <typename InputIt>
    iterator insert_range_impl(const_iterator pos, InputIt first, InputIt last){
        if(first == last){
            return const_cast<iterator>(pos);
        }

        // input iterator 只遍历一次，后续插入统一操作暂存缓冲区。
        vector<T> buffer;
        for(; first != last; ++first){
            buffer.emplace_back(*first);
        }
        return insert_buffer(pos, buffer);
    }

    iterator insert_buffer(const_iterator pos, vector<T>& buffer){
        const size_type count = buffer.size();
        if(count == 0){
            return const_cast<iterator>(pos);
        }

        const size_type old_size = size();
        const size_type old_capacity = capacity();
        const size_type index = pos == cend() ? old_size : (pos - cbegin());
        if(count > max_size() - old_size){
            throw std::length_error("vector::insert: size reached max_size");
        }

        if(old_size + count <= old_capacity){
            if(index == old_size){
                pointer old_finish = finish_;
                pointer new_finish = old_finish;
                try{
                    for(size_type i = 0; i < count; ++i){
                        construct_at(new_finish, c20_stl::move(buffer[i]));
                        ++new_finish;
                    }
                }catch(...){
                    while(new_finish != old_finish){
                        --new_finish;
                        destroy_at(new_finish);
                    }
                    throw;
                }
                finish_ = new_finish;
                return old_finish;
            }

            pointer insert_pos = start_ + index;
            pointer old_finish = finish_;
            const size_type suffix_length = old_size - index;

            if(suffix_length > count){
                pointer raw_finish = old_finish;
                try{
                    for(size_type i = 0; i < count; ++i){
                        construct_at(raw_finish,
                                     c20_stl::move(*(old_finish - count + i)));
                        ++raw_finish;
                    }

                    pointer p = old_finish - count;
                    while(p != insert_pos){
                        --p;
                        *(p + count) = c20_stl::move(*p);
                    }

                    for(size_type i = 0; i < count; ++i){
                        *(insert_pos + i) = c20_stl::move(buffer[i]);
                    }
                }catch(...){
                    while(raw_finish != old_finish){
                        --raw_finish;
                        destroy_at(raw_finish);
                    }
                    throw;
                }

                finish_ = raw_finish;
                return insert_pos;
            }

            pointer new_suffix_begin = insert_pos + count;
            pointer new_suffix_finish = new_suffix_begin;
            pointer new_values_begin = old_finish;
            pointer new_values_finish = new_values_begin;

            try{
                for(pointer p = insert_pos; p != old_finish; ++p){
                    construct_at(new_suffix_finish, c20_stl::move(*p));
                    ++new_suffix_finish;
                }

                // 前 suffix_length 个新元素用于覆盖旧对象，其余构造到裸内存。
                for(size_type i = suffix_length; i < count; ++i){
                    construct_at(new_values_finish, c20_stl::move(buffer[i]));
                    ++new_values_finish;
                }

                for(size_type i = 0; i < suffix_length; ++i){
                    *(insert_pos + i) = c20_stl::move(buffer[i]);
                }
            }catch(...){
                while(new_values_finish != new_values_begin){
                    --new_values_finish;
                    destroy_at(new_values_finish);
                }
                while(new_suffix_finish != new_suffix_begin){
                    --new_suffix_finish;
                    destroy_at(new_suffix_finish);
                }
                throw;
            }

            finish_ = old_finish + count;
            return insert_pos;
        }

        const size_type required_capacity = old_size + count;
        const size_type recommended_capacity = recommend_capacity(required_capacity);
        const size_type new_capacity = recommended_capacity < required_capacity
                                     ? required_capacity
                                     : recommended_capacity;

        pointer old_start = start_;
        pointer old_finish = finish_;
        pointer new_start = allocator_.allocate(new_capacity);
        pointer new_inserted = new_start + index;
        pointer new_prefix_finish = new_start;
        pointer new_values_finish = new_inserted;
        pointer new_suffix = new_inserted + count;
        pointer new_suffix_finish = new_suffix;

        try{
            for(size_type i = 0; i < count; ++i){
                construct_at(new_values_finish, c20_stl::move(buffer[i]));
                ++new_values_finish;
            }

            for(size_type i = 0; i < index; ++i){
                if constexpr(std::is_nothrow_move_constructible_v<T> ||
                             !std::is_copy_constructible_v<T>){
                    construct_at(new_prefix_finish, c20_stl::move(old_start[i]));
                }
                else{
                    construct_at(new_prefix_finish, old_start[i]);
                }
                ++new_prefix_finish;
            }

            for(size_type i = index; i < old_size; ++i){
                if constexpr(std::is_nothrow_move_constructible_v<T> ||
                             !std::is_copy_constructible_v<T>){
                    construct_at(new_suffix_finish, c20_stl::move(old_start[i]));
                }
                else{
                    construct_at(new_suffix_finish, old_start[i]);
                }
                ++new_suffix_finish;
            }
        }catch(...){
            while(new_suffix_finish != new_suffix){
                --new_suffix_finish;
                destroy_at(new_suffix_finish);
            }
            while(new_values_finish != new_inserted){
                --new_values_finish;
                destroy_at(new_values_finish);
            }
            while(new_prefix_finish != new_start){
                --new_prefix_finish;
                destroy_at(new_prefix_finish);
            }
            allocator_.deallocate(new_start, new_capacity);
            throw;
        }

        while(old_finish != old_start){
            --old_finish;
            destroy_at(old_finish);
        }
        if(old_start != nullptr){
            allocator_.deallocate(old_start, old_capacity);
        }

        start_ = new_start;
        finish_ = new_suffix_finish;
        end_of_storage_ = new_start + new_capacity;
        return new_inserted;
    }

    size_type recommend_capacity(size_type requested) const{
        const size_type ms = max_size();
        if(requested > ms){
            throw std::length_error("vector::recommend_capacity: capacity too large");
        }
        const size_type cap = capacity();
        if(cap >= ms / 2) return ms;
        return (cap == 0) ? 1 : cap * 2;
    }

    allocator_type allocator_;
    pointer start_;
    pointer finish_;
    pointer end_of_storage_;

};


}

#endif
