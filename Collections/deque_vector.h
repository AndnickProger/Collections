#ifndef INC_3DGAME_DEQUE_VECTOR_H
#define INC_3DGAME_DEQUE_VECTOR_H

#include <stdexcept>
#include <cstdlib>
#include <cstdint>
#include <memory>
#include <utility>
#include <initializer_list>

namespace bice
{
    template<typename TYPE, typename ALLOCATOR = std::allocator<TYPE>>
    class DequeVector
    {
    public:

        using value_type      = TYPE;
        using size_type       = std::uint64_t;
        using difference_type = std::int64_t;
        using allocator_type  = ALLOCATOR;
        using reference       = TYPE&;
        using const_reference = const TYPE&;
        using pointer         = TYPE*;
        using const_pointer   = const TYPE*;

        DequeVector(allocator_type allocator_ = ALLOCATOR()) :
        allocator(allocator_),
        dequeSize{},
        beginArray{}, endArray{},
        frontPointer{}, backPointer{}
        {}

        explicit DequeVector(const size_type size, allocator_type allocator_ = ALLOCATOR()) :
        allocator(allocator_),
        dequeSize{},
        beginArray{}, endArray{},
        frontPointer{}, backPointer{}
        {
            if (size > 0)
            {
                pointer workArray = allocator.allocate(size);
                pointer workIterator = workArray;
                try
                {
                    for(size_type idx = 0; idx < size; ++idx, ++workIterator)
                    {
                        new(workIterator) value_type();
                    }
                } catch (...)
                {
                    for(auto iter = workArray; iter != workIterator; ++iter)
                    {
                        (*iter).~value_type();
                    }
                    allocator.deallocate(workArray, size);
                    throw;
                }

                dequeSize = size;
                beginArray = workArray;
                endArray = beginArray + size;
                frontPointer = beginArray;
                backPointer = endArray - 1;
            }
        }

        explicit DequeVector(const size_type size, const_reference value, allocator_type allocator_ = ALLOCATOR()) :
        allocator(allocator_),
        dequeSize{},
        beginArray{}, endArray{},
        frontPointer{}, backPointer{}
        {
            if (size > 0)
            {
                pointer workArray = allocator.allocate(size);
                pointer workIterator = workArray;
                try
                {
                    for(size_type idx = 0; idx < size; ++idx, ++workIterator)
                    {
                        new(workIterator) value_type(value);
                    }
                } catch (...)
                {
                    for(auto iter = workArray; iter != workIterator; ++iter)
                    {
                        (*iter).~value_type();
                    }
                    allocator.deallocate(workArray, size);
                    throw;
                }

                dequeSize = size;
                beginArray = workArray;
                endArray = beginArray + size;
                frontPointer = beginArray;
                backPointer = endArray - 1;
            }
        }

        DequeVector(std::initializer_list<value_type> list, allocator_type allocator_ = ALLOCATOR()) :
        allocator(allocator_),
        dequeSize{},
        beginArray{}, endArray{},
        frontPointer{}, backPointer{}
        {
            if (list.size())
            {
                pointer workArray = allocator.allocate(list.size());
                pointer workIterator = workArray;
                try
                {
                    for(auto iter = list.begin(); iter != list.end(); ++iter, ++workIterator)
                    {
                        new(workIterator) value_type(*iter);
                    }
                } catch (...)
                {
                    for(auto d = workArray; d != workIterator; ++d)
                    {
                        (*d).~value_type();
                    }
                    allocator.deallocate(workArray, list.size());
                    throw;
                }

                dequeSize = list.size();
                beginArray = workArray;
                endArray = beginArray + dequeSize;
                frontPointer = beginArray;
                backPointer = endArray - 1;
            }
        }

        template<typename ITERATOR>
        DequeVector(const ITERATOR begin, const ITERATOR end, allocator_type allocator_ = ALLOCATOR()) :
        allocator(allocator_),
        dequeSize{},
        beginArray{}, endArray{},
        frontPointer{}, backPointer{}
        {
            difference_type distance{};
            for(auto iter = begin; iter != end; ++iter)
            {
                ++distance;
            }

            if (distance > 0)
            {
                pointer workArray = allocator.allocate(static_cast<size_type>(distance));
                pointer workIterator = workArray;
                try
                {
                    for(auto iter = begin; iter != end; ++iter, ++workIterator)
                    {
                        new(workIterator) value_type(*iter);
                    }
                } catch (...)
                {
                    for(auto d = workArray; d != workIterator; ++d)
                    {
                        (*d).~value_type();
                    }
                    allocator.deallocate(workArray, static_cast<size_type>(distance));
                    throw;
                }

                dequeSize = static_cast<size_type>(distance);
                beginArray = workArray;
                endArray = beginArray + dequeSize;
                frontPointer = beginArray;
                backPointer = endArray - 1;
            }
        }

        DequeVector(const DequeVector<TYPE, ALLOCATOR>& other) :
        allocator(std::allocator_traits<ALLOCATOR>::select_on_container_copy_construction(other.allocator)),
        dequeSize{},
        beginArray{}, endArray{},
        frontPointer{}, backPointer{}
        {
            if (other.dequeSize > 0)
            {
                pointer workArray = allocator.allocate(other.dequeSize);
                pointer workIterator = workArray;
                try
                {
                    const pointer begin = other.frontPointer;
                    const pointer end = other.backPointer + 1;

                    for(auto iter = begin; iter != end; ++iter, ++workIterator)
                    {
                        new(workIterator) value_type(*iter);
                    }
                } catch (...)
                {
                    for(auto d = workArray; d != workIterator; ++d)
                    {
                        (*d).~value_type();
                    }
                    allocator.deallocate(workArray, other.dequeSize);
                    throw;
                }

                dequeSize = other.dequeSize;
                beginArray = workArray;
                endArray = beginArray + dequeSize;
                frontPointer = beginArray;
                backPointer = endArray - 1;
            }
        }

        DequeVector<TYPE, ALLOCATOR>& operator = (const DequeVector<TYPE, ALLOCATOR>& other)
        {
            if (this == &other)
            {
                return *this;
            }

            if (other.dequeSize == 0)
            {
                // Пустая дека-источник: уничтожаем свои элементы, буфер и ёмкость сохраняем.
                if (dequeSize > 0)
                {
                    const pointer begin = frontPointer;
                    const pointer end = backPointer + 1;
                    for(auto iter = begin; iter != end; ++iter)
                    {
                        (*iter).~value_type();
                    }
                    dequeSize = 0;
                }
                if (beginArray != nullptr)
                {
                    // Инвариант пустой деки: [frontPointer, backPointer + 1) пуст.
                    frontPointer = beginArray + 1;
                    backPointer = beginArray;
                } else
                {
                    frontPointer = nullptr;
                    backPointer = nullptr;
                }
                return *this;
            }

            if (dequeSize == other.dequeSize)
            {
                // Равные размеры: поэлементное присваивание в существующий буфер.
                pointer workIterator = frontPointer;
                const pointer begin = other.frontPointer;
                const pointer end = other.backPointer + 1;

                for(auto iter = begin; iter != end; ++iter)
                {
                    *workIterator = *iter;
                    ++workIterator; // было пропущено: копировался только первый элемент
                }
            } else if (other.dequeSize <= (endArray - beginArray))
            {
                // Новый размер влезает в текущий буфер: переиспользуем его с начала.
                const pointer begin = frontPointer;
                const pointer end = backPointer + 1;
                for(auto iter = begin; iter != end; ++iter)
                {
                    (*iter).~value_type();
                }

                pointer workIterator = beginArray;

                try
                {
                    for(size_type idx = 0; idx < other.dequeSize; ++idx, ++workIterator)
                    {
                        new(workIterator) value_type(other.frontPointer[idx]);
                    }
                } catch (...)
                {
                    for(auto iter = beginArray; iter != workIterator; ++iter)
                    {
                        (*iter).~value_type();
                    }
                    dequeSize = 0;
                    frontPointer = beginArray + 1; // согласованное пустое состояние
                    backPointer = beginArray;
                    return *this;
                }

                dequeSize = other.dequeSize;
                frontPointer = beginArray;
                backPointer = beginArray + dequeSize - 1;
            } else
            {
                // Не влезает: освобождаем и выделяем заново под полный размер.
                if (dequeSize > 0)
                {
                    const pointer begin = frontPointer;
                    const pointer end = backPointer + 1;
                    for(auto iter = begin; iter != end; ++iter)
                    {
                        (*iter).~value_type();
                    }
                }

                if (beginArray != nullptr)
                {
                    const size_type capacity = endArray - beginArray;
                    allocator.deallocate(beginArray, capacity);
                }

                dequeSize = other.dequeSize;
                beginArray = nullptr;
                endArray = nullptr;
                frontPointer = nullptr;
                backPointer = nullptr;

                pointer workArray = allocator.allocate(dequeSize);
                pointer workIterator = workArray;
                try
                {
                    const pointer begin = other.frontPointer;
                    const pointer end = other.backPointer + 1;

                    for(auto iter = begin; iter != end; ++iter, ++workIterator)
                    {
                        new(workIterator) value_type(*iter);
                    }
                } catch (...)
                {
                    for(auto d = workArray; d != workIterator; ++d)
                    {
                        (*d).~value_type();
                    }
                    allocator.deallocate(workArray, dequeSize);
                    dequeSize = 0;
                    return *this;
                }

                beginArray = workArray;
                endArray = beginArray + dequeSize;
                frontPointer = beginArray;
                backPointer = endArray - 1;
            }

            return *this;
        }

        DequeVector(DequeVector<TYPE, ALLOCATOR>&& other) noexcept :
        allocator(std::move(other.allocator)),
        dequeSize(other.dequeSize),
        beginArray(other.beginArray),
        endArray(other.endArray),
        frontPointer(other.frontPointer),
        backPointer(other.backPointer)
        {
            other.dequeSize = 0;
            other.beginArray = nullptr;
            other.endArray = nullptr;
            other.frontPointer = nullptr;
            other.backPointer = nullptr;
        }

        DequeVector<TYPE, ALLOCATOR>& operator = (DequeVector<TYPE, ALLOCATOR>&& other) noexcept
        {
            if (this == &other) // самоприсваивание: без проверки было UB
            {
                return *this;
            }

            if (dequeSize > 0)
            {
                const pointer begin = frontPointer;
                const pointer end = backPointer + 1;
                for(auto iter = begin; iter != end; ++iter)
                {
                    (*iter).~value_type();
                }
            }

            if (beginArray != nullptr)
            {
                const size_type capacity = endArray - beginArray;
                allocator.deallocate(beginArray, capacity);
            }

            dequeSize = other.dequeSize;
            beginArray = other.beginArray;
            endArray = other.endArray;
            frontPointer = other.frontPointer;
            backPointer = other.backPointer;

            other.dequeSize = 0;
            other.beginArray = nullptr;
            other.endArray = nullptr;
            other.frontPointer = nullptr;
            other.backPointer = nullptr;

            return *this;
        }

        ~DequeVector() // без virtual: value-тип
        {
            if (dequeSize > 0)
            {
                const pointer begin = frontPointer;
                const pointer end = backPointer + 1;
                for(auto iter = begin; iter != end; ++iter)
                {
                    (*iter).~value_type();
                }
            }

            if (beginArray != nullptr)
            {
                const size_type capacity = endArray - beginArray;
                allocator.deallocate(beginArray, capacity);
            }
        }

        [[nodiscard]] inline size_type size() const noexcept
        {
            return dequeSize;
        }

        [[nodiscard]] inline size_type capacity() const noexcept
        {
            return endArray - beginArray;
        }

        [[nodiscard]] inline size_type front_capacity() const noexcept
        {
            return frontPointer - beginArray;
        }

        [[nodiscard]] inline size_type back_capacity() const noexcept
        {
            // 0 - 0 - 1 в unsigned давал гигантский мусор на пустой деке.
            if (beginArray == nullptr)
            {
                return 0;
            }
            return endArray - backPointer - 1;
        }

        [[nodiscard]] inline bool empty() const noexcept
        {
            return dequeSize == 0;
        }

        [[nodiscard]] inline reference front()
        {
            if (dequeSize > 0)
            {
                return *frontPointer;
            } else
            {
                throw std::out_of_range("Deque is empty");
            }
        }

        [[nodiscard]] inline const_reference front() const
        {
            if (dequeSize > 0)
            {
                return *frontPointer;
            } else
            {
                throw std::out_of_range("Deque is empty");
            }
        }

        [[nodiscard]] inline reference quick_front()
        {
            return *frontPointer;
        }

        [[nodiscard]] inline const_reference quick_front() const
        {
            return *frontPointer;
        }

        [[nodiscard]] inline reference back()
        {
            if (dequeSize > 0)
            {
                return *backPointer;
            } else
            {
                throw std::out_of_range("Deque is empty");
            }
        }

        [[nodiscard]] inline const_reference back() const
        {
            if (dequeSize > 0)
            {
                return *backPointer;
            } else
            {
                throw std::out_of_range("Deque is empty");
            }
        }

        [[nodiscard]] inline reference quick_back()
        {
            return *backPointer;
        }

        [[nodiscard]] inline const_reference quick_back() const
        {
            return *backPointer;
        }

        void reserve_front(const size_type newFrontCapacity)
        {
            const size_type frontCapacity = frontPointer - beginArray;
            if (newFrontCapacity > frontCapacity)
            {
                const size_type capacity = endArray - beginArray;
                const size_type newCapacity = capacity + newFrontCapacity - frontCapacity;

                pointer workArray = allocator.allocate(newCapacity);
                pointer workIterator = workArray + newFrontCapacity;

                const pointer moveBegin = frontPointer;
                const pointer moveEnd = backPointer + 1;
                pointer moved = moveBegin;

                try
                {
                    for(auto iter = moveBegin; iter != moveEnd; ++iter, ++moved)
                    {
                        new(workIterator) value_type(std::move(*iter));
                        ++workIterator;
                    }
                } catch (...)
                {
                    // Откат: построенное — уничтожить, перемещённые-из — уничтожить,
                    // живой остаток остаётся в старом буфере.
                    for(auto d = workArray + newFrontCapacity; d != workIterator; ++d)
                    {
                        (*d).~value_type();
                    }
                    allocator.deallocate(workArray, newCapacity);

                    for(auto iter = moveBegin; iter != moved; ++iter)
                    {
                        (*iter).~value_type();
                    }
                    frontPointer = moved;
                    dequeSize = static_cast<size_type>(moveEnd - moved);
                    throw;
                }

                // Перемещённые-из элементы уничтожаем перед освобождением памяти.
                for(auto iter = moveBegin; iter != moveEnd; ++iter)
                {
                    (*iter).~value_type();
                }
                allocator.deallocate(beginArray, capacity);

                beginArray = workArray;
                endArray = beginArray + newCapacity;
                frontPointer = beginArray + newFrontCapacity;
                backPointer = frontPointer + dequeSize - 1;
            }
        }

        void shrink_to_fit_front()
        {
            const size_type frontCapacity = frontPointer - beginArray;
            if (frontCapacity > 0)
            {
                const size_type capacity = endArray - beginArray;
                const size_type newCapacity = capacity - frontCapacity;

                if (dequeSize == 0) // пустая дека: просто освобождаем память
                {
                    allocator.deallocate(beginArray, capacity);
                    beginArray = nullptr;
                    endArray = nullptr;
                    frontPointer = nullptr;
                    backPointer = nullptr;
                    return;
                }

                pointer workArray = allocator.allocate(newCapacity);
                pointer workIterator = workArray;

                const pointer moveBegin = frontPointer;
                const pointer moveEnd = backPointer + 1;
                pointer moved = moveBegin;

                try
                {
                    for(auto iter = moveBegin; iter != moveEnd; ++iter, ++moved)
                    {
                        new(workIterator) value_type(std::move(*iter));
                        ++workIterator;
                    }
                } catch (...)
                {
                    for(auto d = workArray; d != workIterator; ++d)
                    {
                        (*d).~value_type();
                    }
                    allocator.deallocate(workArray, newCapacity);

                    for(auto iter = moveBegin; iter != moved; ++iter)
                    {
                        (*iter).~value_type();
                    }
                    frontPointer = moved;
                    dequeSize = static_cast<size_type>(moveEnd - moved);
                    throw;
                }

                for(auto iter = moveBegin; iter != moveEnd; ++iter)
                {
                    (*iter).~value_type();
                }
                allocator.deallocate(beginArray, capacity);

                beginArray = workArray;
                endArray = beginArray + newCapacity;
                frontPointer = beginArray;
                backPointer = frontPointer + dequeSize - 1;
            }
        }

        void reserve_back(const size_type newBackCapacity)
        {
            const size_type backCapacity = endArray - backPointer - 1;
            if (newBackCapacity > backCapacity)
            {
                const size_type capacity = endArray - beginArray;
                const size_type newCapacity = capacity + newBackCapacity - backCapacity;

                pointer workArray = allocator.allocate(newCapacity);
                pointer workStart = workArray + newCapacity - newBackCapacity - 1;
                pointer workIterator = workStart;

                const pointer moveBegin = frontPointer;
                const pointer moveEnd = backPointer; // заполняем с хвоста к голове
                pointer moved = moveEnd;

                try
                {
                    for(auto iter = moveEnd; iter != moveBegin - 1; --iter, --moved)
                    {
                        new(workIterator) value_type(std::move(*iter));
                        --workIterator;
                    }
                } catch (...)
                {
                    for(auto d = workIterator + 1; d != workStart + 1; ++d)
                    {
                        (*d).~value_type();
                    }
                    allocator.deallocate(workArray, newCapacity);

                    for(auto iter = moved + 1; iter != moveEnd + 1; ++iter)
                    {
                        (*iter).~value_type();
                    }
                    backPointer = moved;
                    dequeSize = static_cast<size_type>(moved - moveBegin + 1);
                    throw;
                }

                for(auto iter = moveBegin; iter != moveEnd + 1; ++iter)
                {
                    (*iter).~value_type();
                }
                allocator.deallocate(beginArray, capacity);

                beginArray = workArray;
                endArray = beginArray + newCapacity;
                frontPointer = workIterator + 1;
                backPointer = frontPointer + dequeSize - 1;
            }
        }

        void shrink_to_fit_back()
        {
            const size_type backCapacity = endArray - backPointer - 1;
            if (backCapacity > 0)
            {
                const size_type capacity = endArray - beginArray;
                const size_type newCapacity = capacity - backCapacity;
                const size_type frontCapacity = frontPointer - beginArray;

                if (dequeSize == 0) // пустая дека: просто освобождаем память
                {
                    allocator.deallocate(beginArray, capacity);
                    beginArray = nullptr;
                    endArray = nullptr;
                    frontPointer = nullptr;
                    backPointer = nullptr;
                    return;
                }

                pointer workArray = allocator.allocate(newCapacity);
                pointer workIterator = workArray + frontCapacity;

                const pointer moveBegin = frontPointer;
                const pointer moveEnd = backPointer + 1;
                pointer moved = moveBegin;

                try
                {
                    for(auto iter = moveBegin; iter != moveEnd; ++iter, ++moved)
                    {
                        new(workIterator) value_type(std::move(*iter));
                        ++workIterator;
                    }
                } catch (...)
                {
                    for(auto d = workArray + frontCapacity; d != workIterator; ++d)
                    {
                        (*d).~value_type();
                    }
                    allocator.deallocate(workArray, newCapacity);

                    for(auto iter = moveBegin; iter != moved; ++iter)
                    {
                        (*iter).~value_type();
                    }
                    frontPointer = moved;
                    dequeSize = static_cast<size_type>(moveEnd - moved);
                    throw;
                }

                for(auto iter = moveBegin; iter != moveEnd; ++iter)
                {
                    (*iter).~value_type();
                }
                allocator.deallocate(beginArray, capacity);

                beginArray = workArray;
                endArray = beginArray + newCapacity;
                frontPointer = beginArray + frontCapacity;
                backPointer = frontPointer + dequeSize - 1;
            }
        }

        void push_front(const_reference value)
        {
            if (dequeSize == 0 && beginArray == nullptr)
            {
                pointer workArray = allocator.allocate(1);
                try
                {
                    new(workArray) value_type(value);
                } catch (...)
                {
                    // Объект не был построен — деструктор звать нельзя, только память.
                    allocator.deallocate(workArray, 1);
                    throw;
                }
                dequeSize = 1;
                beginArray = workArray;
                endArray = beginArray + 1;
                frontPointer = beginArray;
                backPointer = frontPointer;
                return;
            }

            const size_type frontCapacity = frontPointer - beginArray;
            const size_type capacity = endArray - beginArray;
            if (frontCapacity == 0)
            {
                if (capacity == 1)
                {
                    reserve_front(2);
                } else if (capacity == 2)
                {
                    reserve_front(4);
                } else
                {
                    reserve_front(capacity + capacity / 2);
                }
            }

            pointer workIterator = frontPointer - 1;
            new(workIterator) value_type(value); // при броске состояние деки не меняется
            ++dequeSize;
            --frontPointer;
        }

        void push_front(value_type&& value)
        {
            if (dequeSize == 0 && beginArray == nullptr)
            {
                pointer workArray = allocator.allocate(1);
                try
                {
                    new(workArray) value_type(std::move(value));
                } catch (...)
                {
                    allocator.deallocate(workArray, 1);
                    throw;
                }
                dequeSize = 1;
                beginArray = workArray;
                endArray = beginArray + 1;
                frontPointer = beginArray;
                backPointer = frontPointer;
                return;
            }

            const size_type frontCapacity = frontPointer - beginArray;
            const size_type capacity = endArray - beginArray;
            if (frontCapacity == 0)
            {
                if (capacity == 1)
                {
                    reserve_front(2);
                } else if (capacity == 2)
                {
                    reserve_front(4);
                } else
                {
                    reserve_front(capacity + capacity / 2); // было frontCapacity * 1.5 — всегда 0, запись за границей буфера
                }
            }

            pointer workIterator = frontPointer - 1;
            new(workIterator) value_type(std::move(value));
            ++dequeSize;
            --frontPointer;
        }

        template<typename... Args>
        void emplace_front(Args&&... args)
        {
            if (dequeSize == 0 && beginArray == nullptr)
            {
                pointer workArray = allocator.allocate(1);
                try
                {
                    new(workArray) value_type(std::forward<Args>(args)...);
                } catch (...)
                {
                    allocator.deallocate(workArray, 1);
                    throw;
                }
                dequeSize = 1;
                beginArray = workArray;
                endArray = beginArray + 1;
                frontPointer = beginArray;
                backPointer = frontPointer;
                return;
            }

            const size_type frontCapacity = frontPointer - beginArray;
            const size_type capacity = endArray - beginArray;

            if (frontCapacity == 0)
            {
                if (capacity == 1)
                {
                    reserve_front(2);
                } else if (capacity == 2)
                {
                    reserve_front(4);
                } else
                {
                    reserve_front(capacity + capacity / 2);
                }
            }

            pointer workIterator = frontPointer - 1;
            new(workIterator) value_type(std::forward<Args>(args)...);
            ++dequeSize;
            --frontPointer;
        }

        void pop_front()
        {
            if (dequeSize > 0)
            {
                (*frontPointer).~value_type();
                --dequeSize;
                ++frontPointer;
            }
        }

        void push_back(const_reference value)
        {
            if (dequeSize == 0 && beginArray == nullptr)
            {
                pointer workArray = allocator.allocate(1);
                try
                {
                    new(workArray) value_type(value);
                } catch (...)
                {
                    allocator.deallocate(workArray, 1);
                    throw;
                }
                dequeSize = 1;
                beginArray = workArray;
                endArray = beginArray + 1;
                frontPointer = beginArray;
                backPointer = frontPointer;
                return;
            }

            const size_type backCapacity = endArray - backPointer - 1;
            const size_type capacity = endArray - beginArray;
            if (backCapacity == 0)
            {
                if (capacity == 1)
                {
                    reserve_back(2);
                } else if (capacity == 2)
                {
                    reserve_back(4);
                } else
                {
                    reserve_back(capacity / 2);
                }
            }

            pointer workIterator = backPointer + 1;
            new(workIterator) value_type(value);
            ++dequeSize;
            ++backPointer;
        }

        void push_back(value_type&& value)
        {
            if (dequeSize == 0 && beginArray == nullptr)
            {
                pointer workArray = allocator.allocate(1);
                try
                {
                    new(workArray) value_type(std::move(value));
                } catch (...)
                {
                    allocator.deallocate(workArray, 1);
                    throw;
                }
                dequeSize = 1;
                beginArray = workArray;
                endArray = beginArray + 1;
                frontPointer = beginArray;
                backPointer = frontPointer;
                return;
            }

            const size_type backCapacity = endArray - backPointer - 1;
            const size_type capacity = endArray - beginArray;
            if (backCapacity == 0)
            {
                if (capacity == 1)
                {
                    reserve_back(2);
                } else if (capacity == 2)
                {
                    reserve_back(4);
                } else
                {
                    reserve_back(capacity / 2);
                }
            }

            pointer workIterator = backPointer + 1;
            new(workIterator) value_type(std::move(value));
            ++dequeSize;
            ++backPointer;
        }

        template<typename... Args>
        void emplace_back(Args&&... args)
        {
            if (dequeSize == 0 && beginArray == nullptr)
            {
                pointer workArray = allocator.allocate(1);
                try
                {
                    new(workArray) value_type(std::forward<Args>(args)...);
                } catch (...)
                {
                    allocator.deallocate(workArray, 1);
                    throw;
                }
                dequeSize = 1;
                beginArray = workArray;
                endArray = beginArray + 1;
                frontPointer = beginArray;
                backPointer = frontPointer;
                return;
            }

            const size_type backCapacity = endArray - backPointer - 1;
            const size_type capacity = endArray - beginArray;
            if (backCapacity == 0)
            {
                if (capacity == 1)
                {
                    reserve_back(2);
                } else if (capacity == 2)
                {
                    reserve_back(4);
                } else
                {
                    reserve_back(capacity / 2);
                }
            }

            pointer workIterator = backPointer + 1;
            new(workIterator) value_type(std::forward<Args>(args)...);
            ++dequeSize;
            ++backPointer;
        }

        void pop_back()
        {
            if (dequeSize > 0)
            {
                (*backPointer).~value_type();
                --dequeSize;
                --backPointer;
            }
        }

        void swap(DequeVector<TYPE, ALLOCATOR>& other) noexcept
        {
            const auto tempSize = dequeSize;
            const auto tempBegin = beginArray;
            const auto tempEnd = endArray;
            const auto tempFront = frontPointer;
            const auto tempBack = backPointer;

            dequeSize = other.dequeSize;
            beginArray = other.beginArray;
            endArray = other.endArray;
            frontPointer = other.frontPointer;
            backPointer = other.backPointer;

            other.dequeSize = tempSize;
            other.beginArray = tempBegin;
            other.endArray = tempEnd;
            other.frontPointer = tempFront;
            other.backPointer = tempBack;
        }

        // noexcept убран: сравнение элементов пользовательского типа может бросить.
        [[nodiscard]] bool operator == (const DequeVector<TYPE, ALLOCATOR>& other) const
        {
            bool equal = true;

            if (dequeSize == other.dequeSize)
            {
                for(size_type idx = 0; idx < dequeSize; ++idx)
                {
                    if (frontPointer[idx] != other.frontPointer[idx])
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

        [[nodiscard]] bool operator != (const DequeVector<TYPE, ALLOCATOR>& other) const
        {
            bool equal = false;

            if (dequeSize == other.dequeSize)
            {
                for(size_type idx = 0; idx < dequeSize; ++idx)
                {
                    if (frontPointer[idx] != other.frontPointer[idx])
                    {
                        equal = true;
                        break;
                    }
                }

            } else
            {
                equal = true;
            }

            return equal;
        }

        [[nodiscard]] bool operator >= (const DequeVector<TYPE, ALLOCATOR>& other) const
        {
            bool equal;

            if (dequeSize == other.dequeSize)
            {
                equal = true;
                pointer left = frontPointer;
                pointer right = other.frontPointer;
                for(std::uint64_t idx = 0; idx < dequeSize; ++idx)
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

            } else if (dequeSize > other.dequeSize)
            {
                equal = true;
                pointer left = frontPointer;
                pointer right = other.frontPointer;
                for(std::uint64_t idx = 0; idx < other.dequeSize; ++idx)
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
                pointer left = frontPointer;
                pointer right = other.frontPointer;
                for(std::uint64_t idx = 0; idx < dequeSize; ++idx)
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

        [[nodiscard]] bool operator > (const DequeVector<TYPE, ALLOCATOR>& other) const
        {
            bool equal;

            if (dequeSize == other.dequeSize)
            {
                equal = false;
                pointer left = frontPointer;
                pointer right = other.frontPointer;
                for(std::uint64_t idx = 0; idx < dequeSize; ++idx)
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
            } else if (dequeSize > other.dequeSize)
            {
                equal = true;
                pointer left = frontPointer;
                pointer right = other.frontPointer;
                for(std::uint64_t idx = 0; idx < other.dequeSize; ++idx)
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
                pointer left = frontPointer;
                pointer right = other.frontPointer;
                for(std::uint64_t idx = 0; idx < dequeSize; ++idx)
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

        [[nodiscard]] bool operator <= (const DequeVector<TYPE, ALLOCATOR>& other) const
        {
            bool equal;

            if (dequeSize == other.dequeSize)
            {
                equal = true;
                pointer left = frontPointer;
                pointer right = other.frontPointer;
                for(std::uint64_t idx = 0; idx < dequeSize; ++idx)
                {
                    if (left[idx] != right[idx])
                    {
                        if (left[idx] < right[idx])
                        {
                            break;
                        } else
                        {
                            equal = false;
                            break;
                        }
                    }
                }
            } else if (dequeSize > other.dequeSize)
            {
                equal = false;
                pointer left = frontPointer;
                pointer right = other.frontPointer;
                for(std::uint64_t idx = 0; idx < other.dequeSize; ++idx)
                {
                    if (left[idx] != right[idx])
                    {
                        if (left[idx] < right[idx])
                        {
                            equal = true;
                            break;
                        } else
                        {
                            break;
                        }
                    }
                }
            } else
            {
                equal = true;
                pointer left = frontPointer;
                pointer right = other.frontPointer;
                for(std::uint64_t idx = 0; idx < dequeSize; ++idx)
                {
                    if (left[idx] != right[idx])
                    {
                        if (left[idx] < right[idx])
                        {
                            break;
                        } else
                        {
                            equal = false;
                            break;
                        }
                    }
                }
            }

            return equal;
        }

        [[nodiscard]] bool operator < (const DequeVector<TYPE, ALLOCATOR>& other) const
        {
            bool equal;

            if (dequeSize == other.dequeSize)
            {
                equal = false;
                pointer left = frontPointer;
                pointer right = other.frontPointer;
                for(std::uint64_t idx = 0; idx < dequeSize; ++idx)
                {
                    if (left[idx] != right[idx])
                    {
                        if (left[idx] < right[idx])
                        {
                            equal = true;
                            break;
                        } else
                        {
                            break;
                        }
                    }
                }
            } else if (dequeSize > other.dequeSize)
            {
                equal = false;
                pointer left = frontPointer;
                pointer right = other.frontPointer;
                for(std::uint64_t idx = 0; idx < other.dequeSize; ++idx)
                {
                    if (left[idx] != right[idx])
                    {
                        if (left[idx] < right[idx])
                        {
                            equal = true;
                            break;
                        } else
                        {
                            break;
                        }
                    }
                }
            } else
            {
                equal = true;
                pointer left = frontPointer;
                pointer right = other.frontPointer;
                for(std::uint64_t idx = 0; idx < dequeSize; ++idx)
                {
                    if (left[idx] != right[idx])
                    {
                        if (left[idx] < right[idx])
                        {
                            break;
                        } else
                        {
                            equal = false;
                            break;
                        }
                    }
                }
            }

            return equal;
        }

    private:

        allocator_type allocator;
        size_type dequeSize;
        pointer beginArray;
        pointer endArray;
        pointer frontPointer;
        pointer backPointer;

    };
}

#endif //INC_3DGAME_DEQUE_VECTOR_H
