#ifndef INC_3DGAME_DYNAMIC_ARRAY_H
#define INC_3DGAME_DYNAMIC_ARRAY_H

#include <stdexcept>
#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>
#include <initializer_list>
#include <limits>
#include <type_traits>
#include <iostream>

namespace bice
{
    // Класс переезжает memcpy и пишет в сырую память присваиванием:
    // это легально только для тривиально копируемых типов.
    template<typename TYPE, typename ALLOCATOR = std::allocator<TYPE>>
    class VectorPOD
    {
        static_assert(std::is_trivially_copyable_v<TYPE>,
                      "VectorPOD requires a trivially copyable value type");

    public:

        using value_type      = TYPE;
        using size_type       = std::uint64_t;
        using difference_type = std::int64_t;
        using allocator_type  = ALLOCATOR;
        using reference       = TYPE&;
        using const_reference = const TYPE&;
        using pointer         = TYPE*;
        using const_pointer   = const TYPE*;

        using iterator       = TYPE*;
        using const_iterator = const TYPE*;

        explicit VectorPOD(allocator_type allocator_ = ALLOCATOR()) :
            allocator(allocator_),
            vectorSize{}, vectorCapacity{},
            beginVector{}, endVector{}
        {
        }

        // Конструктор только ёмкости: память выделена, элементы не заполнены.
        explicit VectorPOD(const size_type count, allocator_type allocator_ = ALLOCATOR()) :
            allocator(allocator_),
            vectorSize{}, vectorCapacity{},
            beginVector{}, endVector{}
        {
            if (count > 0)
            {
                beginVector = allocator.allocate(count);
                vectorCapacity = count;
                endVector = beginVector + vectorSize;
            }
        }

        VectorPOD(const size_type count, const_reference value, allocator_type allocator_ = ALLOCATOR()) :
            allocator(allocator_),
            vectorSize{}, vectorCapacity{},
            beginVector{}, endVector{}
        {
            if (count > 0)
            {
                beginVector = allocator.allocate(count);
                try
                {
                    for (size_type idx = 0; idx < count; ++idx)
                    {
                        beginVector[idx] = value;
                    }
                } catch (...)
                {
                    allocator.deallocate(beginVector, count);
                    beginVector = nullptr;
                    throw;
                }
                vectorSize = count;
                vectorCapacity = count;
                endVector = beginVector + vectorSize;
            }
        }

        VectorPOD(const std::initializer_list<value_type> list, allocator_type allocator_ = ALLOCATOR()) :
            allocator(allocator_),
            vectorSize{}, vectorCapacity{},
            beginVector{}, endVector{}
        {
            if (!list.empty())
            {
                beginVector = allocator.allocate(list.size());
                try
                {
                    pointer dst = beginVector;
                    for (const value_type& item : list)
                    {
                        *dst = item;
                        ++dst;
                    }
                } catch (...)
                {
                    allocator.deallocate(beginVector, list.size());
                    beginVector = nullptr;
                    throw;
                }
                vectorSize = list.size();
                vectorCapacity = list.size();
                endVector = beginVector + vectorSize;
            }
        }

        template<typename ITERATOR>
        VectorPOD(const ITERATOR begin, const ITERATOR end, allocator_type allocator_ = ALLOCATOR()) :
            allocator(allocator_),
            vectorSize{}, vectorCapacity{},
            beginVector{}, endVector{}
        {
            difference_type count{0};
            for (auto iter = begin; iter != end; ++iter)
            {
                ++count;
            }

            if (count > 0)
            {
                beginVector = allocator.allocate(static_cast<size_type>(count));
                try
                {
                    pointer dst = beginVector;
                    for (auto iter = begin; iter != end; ++iter)
                    {
                        *dst = *iter;
                        ++dst;
                    }
                } catch (...)
                {
                    allocator.deallocate(beginVector, static_cast<size_type>(count));
                    beginVector = nullptr;
                    throw;
                }
                vectorSize = static_cast<size_type>(count);
                vectorCapacity = vectorSize;
                endVector = beginVector + vectorSize;
            }
        }

        VectorPOD(const VectorPOD<TYPE, ALLOCATOR>& other) :
            allocator(std::allocator_traits<ALLOCATOR>::select_on_container_copy_construction(other.allocator)),
            vectorSize(other.vectorSize),
            vectorCapacity(other.vectorCapacity),
            beginVector{},
            endVector{}
        {
            if (vectorCapacity > 0)
            {
                beginVector = allocator.allocate(vectorCapacity);
                endVector = beginVector + vectorSize;
                if (vectorSize > 0)
                {
                    std::memcpy(static_cast<void*>(beginVector),
                                static_cast<const void*>(other.beginVector),
                                vectorSize * sizeof(TYPE));
                }
            }
        }

        // Copy-and-swap: сильная гарантия, самоприсваивание безопасно.
        VectorPOD<TYPE, ALLOCATOR>& operator = (const VectorPOD<TYPE, ALLOCATOR>& other)
        {
            VectorPOD tmp(other);
            swap(tmp);
            return *this;
        }

        VectorPOD(VectorPOD<TYPE, ALLOCATOR>&& other) noexcept :
            allocator(std::move(other.allocator)),
            vectorSize(other.vectorSize),
            vectorCapacity(other.vectorCapacity),
            beginVector(other.beginVector),
            endVector(other.endVector)
        {
            other.vectorSize = {};
            other.vectorCapacity = {};
            other.beginVector = nullptr;
            other.endVector = nullptr;
        }

        VectorPOD<TYPE, ALLOCATOR>& operator = (VectorPOD<TYPE, ALLOCATOR>&& other)
        {
            if (this == &other) // самоприсваивание: без проверки было UB
            {
                return *this;
            }

            if (beginVector != nullptr)
            {
                allocator.deallocate(beginVector, vectorCapacity);
            }

            allocator = std::move(other.allocator);
            vectorSize = other.vectorSize;
            vectorCapacity = other.vectorCapacity;
            beginVector = other.beginVector;
            endVector = other.endVector;

            other.vectorSize = {};
            other.vectorCapacity = {};
            other.beginVector = nullptr;
            other.endVector = nullptr;

            return *this;
        }

        // Без virtual и без явного вызова деструктора аллокатора:
        // деструктор члена отработает сам, второй вызов был UB.
        ~VectorPOD()
        {
            if (beginVector != nullptr)
            {
                allocator.deallocate(beginVector, vectorCapacity);
            }
        }

        [[nodiscard]] iterator begin() noexcept
        {
            return beginVector;
        }

        [[nodiscard]] const_iterator cbegin() const noexcept
        {
            return beginVector;
        }

        [[nodiscard]] iterator end() noexcept
        {
            return endVector;
        }

        [[nodiscard]] const_iterator cend() const noexcept
        {
            return endVector;
        }

        [[nodiscard]] pointer begin_ptr() noexcept
        {
            return beginVector;
        }

        [[nodiscard]] pointer end_ptr() noexcept
        {
            return endVector;
        }

        [[nodiscard]] const_pointer cbegin_ptr() const noexcept
        {
            return beginVector;
        }

        [[nodiscard]] const_pointer cend_ptr() const noexcept
        {
            return endVector;
        }

        [[nodiscard]] size_type size() const noexcept
        {
            return vectorSize;
        }

        [[nodiscard]] size_type capacity() const noexcept
        {
            return vectorCapacity;
        }

        [[nodiscard]] size_type max_size() const noexcept
        {
            return std::numeric_limits<size_type>::max() / sizeof(TYPE);
        }

        [[nodiscard]] allocator_type get_allocator() const noexcept
        {
            return allocator;
        }

        [[nodiscard]] pointer data() noexcept
        {
            return beginVector;
        }

        [[nodiscard]] const_pointer data() const noexcept
        {
            return beginVector;
        }

        void reserve(const size_type newCapacity)
        {
            if (newCapacity > vectorCapacity)
            {
                // Сначала выделяем новое: при неудаче вектор не тронут, старый буфер не утёк.
                pointer newArray = allocator.allocate(newCapacity);

                if (vectorSize > 0)
                {
                    std::memcpy(static_cast<void*>(newArray),
                                static_cast<void*>(beginVector),
                                vectorSize * sizeof(TYPE));
                }

                if (beginVector != nullptr)
                {
                    allocator.deallocate(beginVector, vectorCapacity);
                }

                vectorCapacity = newCapacity;
                beginVector = newArray;
                endVector = beginVector + vectorSize;
            }
        }

        void shrink_to_fit()
        {
            if (vectorSize == 0)
            {
                if (beginVector != nullptr)
                {
                    allocator.deallocate(beginVector, vectorCapacity);
                    beginVector = nullptr;
                    endVector = nullptr;
                    vectorCapacity = 0;
                }
                return;
            }

            if (vectorCapacity > vectorSize)
            {
                pointer newArray = allocator.allocate(vectorSize);

                std::memcpy(static_cast<void*>(newArray),
                            static_cast<void*>(beginVector),
                            vectorSize * sizeof(TYPE));

                allocator.deallocate(beginVector, vectorCapacity);
                vectorCapacity = vectorSize;
                beginVector = newArray;
                endVector = beginVector + vectorSize;
            }
        }

        void resize(const size_type count)
        {
            resize(count, value_type());
        }

        void resize(const size_type count, const_reference value)
        {
            if (count < vectorSize)
            {
                vectorSize = count;
                endVector = beginVector + vectorSize;
                return;
            }

            if (count == vectorSize)
            {
                return;
            }

            if (count > vectorCapacity)
            {
                reserve(count);
            }

            for (size_type idx = vectorSize; idx < count; ++idx)
            {
                beginVector[idx] = value;
            }
            vectorSize = count;
            endVector = beginVector + vectorSize;
        }

        // Восстанавливает инвариант endVector == beginVector + vectorSize
        // (в исходнике clear() не трогал endVector — обход begin()..end()
        // продолжал выдавать старые элементы).
        void clear()
        {
            vectorSize = 0;
            endVector = beginVector;
        }

        [[nodiscard]] reference front()
        {
            if (vectorSize > 0)
            {
                return beginVector[0];
            } else
            {
                throw std::out_of_range("Vector is empty");
            }
        }

        [[nodiscard]] const_reference front() const
        {
            if (vectorSize > 0)
            {
                return beginVector[0];
            } else
            {
                throw std::out_of_range("Vector is empty");
            }
        }

        [[nodiscard]] reference back()
        {
            if (vectorSize > 0)
            {
                return beginVector[vectorSize - 1];
            } else
            {
                throw std::out_of_range("Vector is empty");
            }
        }

        [[nodiscard]] const_reference back() const
        {
            if (vectorSize > 0)
            {
                return beginVector[vectorSize - 1];
            } else
            {
                throw std::out_of_range("Vector is empty");
            }
        }

        void push_back(const_reference value)
        {
            if (vectorSize == vectorCapacity)
            {
                reserve(growCapacity(vectorCapacity));
            }

            beginVector[vectorSize] = value;
            ++vectorSize;
            ++endVector;
        }

        void push_back(value_type&& value)
        {
            if (vectorSize == vectorCapacity)
            {
                reserve(growCapacity(vectorCapacity));
            }

            beginVector[vectorSize] = std::move(value);
            ++vectorSize;
            ++endVector;
        }

        void pop_back()
        {
            if (vectorSize > 0)
            {
                --vectorSize;
                --endVector; // декремент нужен всегда, а не только при обнулении размера
            }
        }

        void assign(const size_type count, const_reference value)
        {
            if (count == 0)
            {
                if (beginVector != nullptr)
                {
                    allocator.deallocate(beginVector, vectorCapacity);
                    beginVector = nullptr;
                    endVector = nullptr;
                    vectorCapacity = 0;
                }
                vectorSize = 0;
                endVector = beginVector;
                return;
            }

            // Сначала выделяем и заполняем новое, потом освобождаем старое:
            // при неудачной аллокации вектор не тронут, при источнике из себя — безопасно.
            pointer newArray = allocator.allocate(count);
            try
            {
                for (size_type idx = 0; idx < count; ++idx)
                {
                    newArray[idx] = value;
                }
            } catch (...)
            {
                allocator.deallocate(newArray, count);
                throw;
            }

            if (beginVector != nullptr)
            {
                allocator.deallocate(beginVector, vectorCapacity);
            }

            beginVector = newArray;
            vectorCapacity = count;
            vectorSize = count;
            endVector = beginVector + count;
        }

        template<typename ITERATOR>
        void assign(ITERATOR first, ITERATOR last)
        {
            difference_type length{0}; // в исходнике был неинициализированный мусор
            for (auto iter = first; iter != last; ++iter)
            {
                ++length;
            }

            if (length <= 0)
            {
                if (length < 0)
                {
                    throw std::out_of_range("The distance between iterators cannot be negative");
                }
                // Пустой диапазон — очищаем содержимое, сохраняя ёмкость.
                vectorSize = 0;
                endVector = beginVector;
                return;
            }

            pointer newArray = allocator.allocate(static_cast<size_type>(length));
            try
            {
                pointer dst = newArray;
                for (auto iter = first; iter != last; ++iter)
                {
                    *dst = *iter;
                    ++dst;
                }
            } catch (...)
            {
                allocator.deallocate(newArray, static_cast<size_type>(length));
                throw;
            }

            // Старый буфер освобождаем после копирования — assign из собственного
            // диапазона больше не читает освобождённую память.
            if (beginVector != nullptr)
            {
                allocator.deallocate(beginVector, vectorCapacity);
            }

            beginVector = newArray;
            vectorCapacity = static_cast<size_type>(length);
            vectorSize = vectorCapacity;
            endVector = beginVector + vectorSize;
        }

        void insert_idx(const size_type position, const_reference value)
        {
            checkInsertPosition(position, 1);
            makeRoom(position, 1);
            beginVector[position] = value;
        }

        void insert_idx(const size_type position, value_type&& value)
        {
            checkInsertPosition(position, 1);
            makeRoom(position, 1);
            beginVector[position] = std::move(value);
        }

        void insert_idx(const size_type position, const size_type count, const_reference value)
        {
            checkInsertPosition(position, count);
            if (count == 0)
            {
                return; // пустая вставка — корректное отсутствие операции
            }

            makeRoom(position, count);
            for (size_type idx = position; idx < position + count; ++idx)
            {
                beginVector[idx] = value;
            }
        }

        template<typename ITERATOR>
        void insert_idx_itr(const size_type position, const ITERATOR first, const ITERATOR last)
        {
            difference_type length{0};
            for (auto iter = first; iter != last; ++iter)
            {
                ++length;
            }

            checkInsertPosition(position, static_cast<size_type>(length));
            if (length <= 0)
            {
                if (length < 0)
                {
                    throw std::out_of_range("The distance between iterators cannot be negative");
                }
                return;
            }

            // Защита от самовставки: если итераторы — указатели в собственный буфер,
            // снимаем копию диапазона до сдвига и переезда.
            pointer source = nullptr;
            pointer tempBuffer = nullptr;
            if constexpr (std::is_pointer_v<ITERATOR>)
            {
                if (first >= beginVector && first < endVector)
                {
                    tempBuffer = allocator.allocate(static_cast<size_type>(length));
                    std::memcpy(static_cast<void*>(tempBuffer),
                                static_cast<const void*>(first),
                                static_cast<size_type>(length) * sizeof(TYPE));
                    source = tempBuffer;
                }
            }

            makeRoom(position, static_cast<size_type>(length));

            const_pointer readFrom = (source != nullptr) ? source : getPointer(first);
            for (size_type idx = 0; idx < static_cast<size_type>(length); ++idx)
            {
                beginVector[position + idx] = readFrom[idx];
            }

            if (tempBuffer != nullptr)
            {
                allocator.deallocate(tempBuffer, static_cast<size_type>(length));
            }
        }

        void insert_idx(const size_type position, std::initializer_list<value_type> list)
        {
            checkInsertPosition(position, list.size());
            if (list.empty())
            {
                return;
            }

            makeRoom(position, list.size());
            pointer dst = beginVector + position;
            for (const value_type& item : list)
            {
                *dst = item;
                ++dst;
            }
        }

        iterator insert(const_iterator position, const_reference value)
        {
            const size_type insertIndex = checkIteratorPosition(position, 1);
            makeRoom(insertIndex, 1);
            beginVector[insertIndex] = value;
            return beginVector + insertIndex;
        }

        iterator insert(const_iterator position, value_type&& value)
        {
            const size_type insertIndex = checkIteratorPosition(position, 1);
            makeRoom(insertIndex, 1);
            beginVector[insertIndex] = std::move(value);
            return beginVector + insertIndex;
        }

        iterator insert(const_iterator position, const size_type count, const_reference value)
        {
            const size_type insertIndex = checkIteratorPosition(position, count);
            if (count == 0)
            {
                return beginVector + insertIndex;
            }

            makeRoom(insertIndex, count);
            for (size_type idx = insertIndex; idx < insertIndex + count; ++idx)
            {
                beginVector[idx] = value;
            }
            return beginVector + insertIndex;
        }

        template<typename ITERATOR>
        iterator insert(const_iterator position, ITERATOR first, ITERATOR last)
        {
            difference_type length{0};
            for (auto iter = first; iter != last; ++iter)
            {
                ++length;
            }

            const size_type insertIndex = checkIteratorPosition(position, static_cast<size_type>(length));
            if (length <= 0)
            {
                if (length < 0)
                {
                    throw std::out_of_range("The distance between iterators cannot be negative");
                }
                return beginVector + insertIndex;
            }

            pointer source = nullptr;
            pointer tempBuffer = nullptr;
            if constexpr (std::is_pointer_v<ITERATOR>)
            {
                if (first >= beginVector && first < endVector)
                {
                    tempBuffer = allocator.allocate(static_cast<size_type>(length));
                    std::memcpy(static_cast<void*>(tempBuffer),
                                static_cast<const void*>(first),
                                static_cast<size_type>(length) * sizeof(TYPE));
                    source = tempBuffer;
                }
            }

            makeRoom(insertIndex, static_cast<size_type>(length));

            const_pointer readFrom = (source != nullptr) ? source : getPointer(first);
            for (size_type idx = 0; idx < static_cast<size_type>(length); ++idx)
            {
                beginVector[insertIndex + idx] = readFrom[idx];
            }

            if (tempBuffer != nullptr)
            {
                allocator.deallocate(tempBuffer, static_cast<size_type>(length));
            }

            return beginVector + insertIndex;
        }

        iterator insert(const_iterator position, std::initializer_list<value_type> list)
        {
            const size_type insertIndex = checkIteratorPosition(position, list.size());
            if (list.empty())
            {
                return beginVector + insertIndex;
            }

            makeRoom(insertIndex, list.size());
            pointer dst = beginVector + insertIndex;
            for (const value_type& item : list)
            {
                *dst = item;
                ++dst;
            }
            return beginVector + insertIndex;
        }

        void erase(const size_type position)
        {
            if (vectorSize == 0 || position >= vectorSize)
            {
                throw std::out_of_range("Index out of bounds");
            }

            for (size_type idx = position; idx < vectorSize - 1; ++idx)
            {
                beginVector[idx] = beginVector[idx + 1];
            }
            --vectorSize;
            --endVector;
        }

        // Удаляет диапазон [beginIndex, endIndex).
        void erase(const size_type beginIndex, const size_type endIndex)
        {
            if (beginIndex > endIndex || endIndex > vectorSize)
            {
                throw std::out_of_range("Indices out of bounds");
            }

            const size_type length = endIndex - beginIndex;
            if (length == 0)
            {
                return;
            }

            const size_type tailCount = vectorSize - endIndex;
            for (size_type idx = 0; idx < tailCount; ++idx)
            {
                beginVector[beginIndex + idx] = beginVector[endIndex + idx];
            }

            vectorSize -= length;
            endVector = beginVector + vectorSize;
        }

        iterator erase(const_iterator position)
        {
            if (vectorSize == 0)
            {
                throw std::out_of_range("Vector is empty");
            }

            const difference_type eraseIndex = position - beginVector;
            if (eraseIndex < 0 || eraseIndex >= static_cast<difference_type>(vectorSize))
            {
                throw std::out_of_range("Iterator out of bounds");
            }

            for (size_type idx = static_cast<size_type>(eraseIndex); idx < vectorSize - 1; ++idx)
            {
                beginVector[idx] = beginVector[idx + 1];
            }
            --vectorSize;
            --endVector;

            return beginVector + eraseIndex;
        }

        iterator erase(const_iterator first, const_iterator last)
        {
            const difference_type beginIndex = first - beginVector;
            const difference_type length = last - first;

            if (beginIndex < 0 || length < 0 ||
                beginIndex + length > static_cast<difference_type>(vectorSize))
            {
                throw std::out_of_range("Iterators out of bounds");
            }

            if (length == 0)
            {
                return beginVector + beginIndex;
            }

            const size_type idxBegin = static_cast<size_type>(beginIndex);
            const size_type idxLength = static_cast<size_type>(length);
            const size_type tailCount = vectorSize - idxBegin - idxLength;

            for (size_type idx = 0; idx < tailCount; ++idx)
            {
                beginVector[idxBegin + idx] = beginVector[idxBegin + idx + idxLength];
            }

            vectorSize -= idxLength;
            endVector = beginVector + vectorSize;

            return beginVector + idxBegin;
        }

        [[nodiscard]] reference at(const size_type index)
        {
            if (index < vectorSize)
            {
                return beginVector[index];
            } else
            {
                throw std::out_of_range("Index out of bounds");
            }
        }

        [[nodiscard]] const_reference at(const size_type index) const
        {
            if (index < vectorSize)
            {
                return beginVector[index];
            } else
            {
                throw std::out_of_range("Index out of bounds");
            }
        }

        [[nodiscard]] reference operator [] (const size_type index) noexcept
        {
            return beginVector[index];
        }

        [[nodiscard]] const_reference operator [] (const size_type index) const noexcept
        {
            return beginVector[index];
        }

        void swap(VectorPOD<TYPE, ALLOCATOR>& other) noexcept
        {
            std::swap(allocator,      other.allocator);
            std::swap(vectorSize,     other.vectorSize);
            std::swap(vectorCapacity, other.vectorCapacity);
            std::swap(beginVector,    other.beginVector);
            std::swap(endVector,      other.endVector);
        }

        void print() const noexcept
        {
            std::cout << "VectorPOD: size = " << vectorSize << ", capacity = " << vectorCapacity << std::endl;
            for (auto iter = beginVector; iter != endVector; ++iter)
            {
                std::cout << *iter << ", ";
            }
            std::cout << std::endl;
        }

    private:

        // Политика роста как в исходнике: 1 -> 2 -> 3 -> 4 -> 6 -> 9 -> ...
        // Целочисленная арифметика вместо capacity * 1.5.
        [[nodiscard]] static size_type growCapacity(const size_type current) noexcept
        {
            if (current == 0)
            {
                return 1;
            }
            if (current == 1)
            {
                return 2;
            }
            return current + current / 2;
        }

        // Проверка позиции для индексной вставки: допускается также вставка в конец
        // (в исходнике position == vectorSize отбрасывалась — push_back через insert был невозможен).
        void checkInsertPosition(const size_type position, const size_type count) const
        {
            if (position + count > vectorSize && position > vectorSize)
            {
                throw std::out_of_range("Index out of bounds");
            }
        }

        // Проверка позиции для итераторной вставки. Возвращает индекс вставки.
        size_type checkIteratorPosition(const const_iterator position, const size_type count) const
        {
            const difference_type insertIndex = position - beginVector;
            if (insertIndex < 0 ||
                insertIndex > static_cast<difference_type>(vectorSize) ||
                (position + count > endVector && insertIndex + static_cast<difference_type>(count) >
                    static_cast<difference_type>(vectorSize)))
            {
                throw std::out_of_range("Iterator out of bounds");
            }
            return static_cast<size_type>(insertIndex);
        }

        // Готовит место под count элементов в position: растит буфер при нужде
        // (условие было "впритык" и пропускало рост — запись шла за границей буфера)
        // и сдвигает хвост вправо. Возвращает старый размер.
        size_type makeRoom(const size_type position, const size_type count)
        {
            if (vectorSize + count > vectorCapacity)
            {
                const size_type needed = vectorSize + count;
                const size_type grown = growCapacity(vectorCapacity);
                reserve(needed > grown ? needed : grown);
            }

            for (size_type idx = vectorSize; idx > position; --idx)
            {
                beginVector[idx + count - 1] = beginVector[idx - 1];
            }

            const size_type oldSize = vectorSize;
            vectorSize += count;
            endVector = beginVector + vectorSize;
            return oldSize;
        }

        // Для сырых указателей снимает константность без reinterpret_cast;
        // для итераторов-классов используется оператор * в цикле выше.
        static const_pointer getPointer(const const_iterator it)
        {
            return it;
        }

        allocator_type allocator;

        size_type vectorSize;
        size_type vectorCapacity;
        pointer beginVector;
        pointer endVector;
    };

    template<typename TYPE, typename ALLOCATOR = std::allocator<TYPE>>
    bool operator == (const VectorPOD<TYPE, ALLOCATOR>& left, const VectorPOD<TYPE, ALLOCATOR>& right)
    {
        bool equal = true;

        if (left.size() == right.size())
        {
            for (std::uint64_t idx = 0; idx < left.size(); ++idx)
            {
                if (left[idx] != right[idx])
                {
                    equal = false;
                    break;
                }
            }
        } else
        {
            equal = false;
        }

        return equal;
    }

    template<typename TYPE, typename ALLOCATOR = std::allocator<TYPE>>
    bool operator != (const VectorPOD<TYPE, ALLOCATOR>& left, const VectorPOD<TYPE, ALLOCATOR>& right)
    {
        return !(left == right);
    }

    template<typename TYPE, typename ALLOCATOR = std::allocator<TYPE>>
    bool operator >= (const VectorPOD<TYPE, ALLOCATOR>& left, const VectorPOD<TYPE, ALLOCATOR>& right)
    {
        bool equal;

        if (left.size() == right.size())
        {
            equal = true;
            for (std::uint64_t idx = 0; idx < left.size(); ++idx)
            {
                if (left[idx] != right[idx])
                {
                    if (left[idx] > right[idx])
                    {
                        break;
                    } else
                    {
                        equal = false;
                        break;
                    }
                }
            }
        } else if (left.size() > right.size())
        {
            equal = true;
            for (std::uint64_t idx = 0; idx < right.size(); ++idx)
            {
                if (left[idx] != right[idx])
                {
                    if (left[idx] > right[idx])
                    {
                        break;
                    } else
                    {
                        equal = false;
                        break;
                    }
                }
            }
        } else
        {
            equal = false;
            for (std::uint64_t idx = 0; idx < left.size(); ++idx)
            {
                if (left[idx] != right[idx])
                {
                    if (left[idx] > right[idx])
                    {
                        equal = true;
                        break;
                    } else
                    {
                        break;
                    }
                }
            }
        }

        return equal;
    }

    template<typename TYPE, typename ALLOCATOR = std::allocator<TYPE>>
    bool operator > (const VectorPOD<TYPE, ALLOCATOR>& left, const VectorPOD<TYPE, ALLOCATOR>& right)
    {
        bool equal;

        if (left.size() == right.size())
        {
            equal = false;
            for (std::uint64_t idx = 0; idx < left.size(); ++idx)
            {
                if (left[idx] != right[idx])
                {
                    if (left[idx] > right[idx])
                    {
                        equal = true;
                        break;
                    } else
                    {
                        break;
                    }
                }
            }
        } else if (left.size() > right.size())
        {
            equal = true;
            for (std::uint64_t idx = 0; idx < right.size(); ++idx)
            {
                if (left[idx] != right[idx])
                {
                    if (left[idx] > right[idx])
                    {
                        break;
                    } else
                    {
                        equal = false;
                        break;
                    }
                }
            }
        } else
        {
            equal = false;
            for (std::uint64_t idx = 0; idx < left.size(); ++idx)
            {
                if (left[idx] != right[idx])
                {
                    if (left[idx] > right[idx])
                    {
                        equal = true;
                        break;
                    } else
                    {
                        break;
                    }
                }
            }
        }

        return equal;
    }

    template<typename TYPE, typename ALLOCATOR = std::allocator<TYPE>>
    bool operator <= (const VectorPOD<TYPE, ALLOCATOR>& left, const VectorPOD<TYPE, ALLOCATOR>& right)
    {
        return right >= left;
    }

    template<typename TYPE, typename ALLOCATOR = std::allocator<TYPE>>
    bool operator < (const VectorPOD<TYPE, ALLOCATOR>& left, const VectorPOD<TYPE, ALLOCATOR>& right)
    {
        return right > left;
    }
}

#endif //INC_3DGAME_DYNAMIC_ARRAY_H
