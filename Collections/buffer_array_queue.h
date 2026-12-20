#ifndef THREADPOOL_BUFFER_ARRAY_QUEUE_H
#define THREADPOOL_BUFFER_ARRAY_QUEUE_H

#include <stdexcept>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <utility>
#include <initializer_list>

namespace th_pool
{
    template<typename TYPE, typename ALLOCATOR = std::allocator<TYPE>>
    class BufferArrayQueue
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

        BufferArrayQueue(allocator_type allocator_ = ALLOCATOR()) :
        allocator(allocator_),
        queueSize{},
        beginArray{}, endArray{},
        frontPtr{}, backPtr{}
        {}

        explicit BufferArrayQueue(const_reference value, allocator_type allocator_ = ALLOCATOR()) :
        allocator(allocator_),
        queueSize{},
        beginArray{}, endArray{},
        frontPtr{}, backPtr{}
        {
            pointer workArray = allocator.allocate(1);
            try
            {
                new(workArray) value_type(value);
            } catch (...)
            {
                // Объект не был построен — деструктор звать нельзя, освобождаем только память.
                allocator.deallocate(workArray, 1);
                throw;
            }
            queueSize = 1;
            beginArray = workArray;
            endArray = beginArray + 1;
            frontPtr = beginArray;
            backPtr = frontPtr;
        }

        BufferArrayQueue(std::initializer_list<value_type> list, allocator_type allocator_ = ALLOCATOR()) :
        allocator(allocator_),
        queueSize{},
        beginArray{}, endArray{},
        frontPtr{}, backPtr{}
        {
            if (list.empty())
            {
                return;
            }

            pointer workArray = allocator.allocate(list.size());
            pointer workIterator = workArray;
            try
            {
                for (auto iter = list.begin(); iter != list.end(); ++iter, ++workIterator)
                {
                    new(workIterator) value_type(*iter);
                }
            } catch (...)
            {
                for (auto d = workArray; d != workIterator; ++d)
                {
                    (*d).~value_type();
                }
                allocator.deallocate(workArray, list.size());
                throw;
            }

            queueSize = list.size();
            beginArray = workArray;
            endArray = beginArray + queueSize;
            frontPtr = beginArray;
            backPtr = endArray - 1;
        }

        template<typename ITERATOR>
        BufferArrayQueue(ITERATOR begin, ITERATOR end, allocator_type allocator_ = ALLOCATOR()) :
        allocator(allocator_),
        queueSize{},
        beginArray{}, endArray{},
        frontPtr{}, backPtr{}
        {
            difference_type distance{0};
            for (auto iter = begin; iter != end; ++iter)
            {
                ++distance;
            }

            // Пустой диапазон теперь допустим: получаем пустую очередь, а не исключение.
            if (distance == 0)
            {
                return;
            }

            pointer workArray = allocator.allocate(static_cast<size_type>(distance));
            pointer workIterator = workArray;
            try
            {
                for (auto iter = begin; iter != end; ++iter, ++workIterator)
                {
                    new(workIterator) value_type(*iter);
                }
            } catch (...)
            {
                for (auto d = workArray; d != workIterator; ++d)
                {
                    (*d).~value_type();
                }
                allocator.deallocate(workArray, static_cast<size_type>(distance));
                throw;
            }

            queueSize = static_cast<size_type>(distance);
            beginArray = workArray;
            endArray = beginArray + queueSize;
            frontPtr = beginArray;
            backPtr = endArray - 1;
        }

        BufferArrayQueue(const BufferArrayQueue<TYPE, ALLOCATOR>& other) :
        allocator(std::allocator_traits<ALLOCATOR>::select_on_container_copy_construction(other.allocator)),
        queueSize{},
        beginArray{}, endArray{},
        frontPtr{}, backPtr{}
        {
            if (other.queueSize == 0)
            {
                return;
            }

            pointer workArray = allocator.allocate(other.queueSize);
            pointer workIterator = workArray;
            try
            {
                // Обход источника по кольцу с сохранением порядка очереди.
                pointer src = other.frontPtr;
                for (size_type idx = 0; idx < other.queueSize; ++idx, ++workIterator)
                {
                    new(workIterator) value_type(*src);
                    src = nextPtr(src, other.beginArray, other.endArray);
                }
            } catch (...)
            {
                for (auto d = workArray; d != workIterator; ++d)
                {
                    (*d).~value_type();
                }
                allocator.deallocate(workArray, other.queueSize);
                throw;
            }

            queueSize = other.queueSize;
            beginArray = workArray;
            endArray = beginArray + queueSize;
            frontPtr = beginArray;
            backPtr = endArray - 1;
        }

        BufferArrayQueue<TYPE, ALLOCATOR>& operator = (const BufferArrayQueue<TYPE, ALLOCATOR>& other)
        {
            if (this == &other)
            {
                return *this;
            }

            if (other.queueSize <= capacity())
            {
                // Влезает в текущий буфер: уничтожаем старое и строим заново с начала буфера.
                destroyElements();

                if (other.queueSize > 0)
                {
                    pointer workIterator = beginArray;
                    try
                    {
                        pointer src = other.frontPtr;
                        for (size_type idx = 0; idx < other.queueSize; ++idx, ++workIterator)
                        {
                            new(workIterator) value_type(*src);
                            src = nextPtr(src, other.beginArray, other.endArray);
                        }
                    } catch (...)
                    {
                        for (auto d = beginArray; d != workIterator; ++d)
                        {
                            (*d).~value_type();
                        }
                        queueSize = 0;
                        frontPtr = beginArray;
                        backPtr = endArray - 1;
                        return *this;
                    }

                    queueSize = other.queueSize;
                    frontPtr = beginArray;
                    backPtr = beginArray + queueSize - 1;
                } else
                {
                    // Пустой источник: ёмкость сохраняем, состояние согласовано.
                    queueSize = 0;
                    frontPtr = beginArray;
                    backPtr = endArray - 1;
                }
            } else
            {
                // Не влезает: переезд через временный объект — при неудаче this не тронут.
                BufferArrayQueue tmp(other);

                destroyElements();
                allocator.deallocate(beginArray, capacity());

                queueSize = tmp.queueSize;
                beginArray = tmp.beginArray;
                endArray   = tmp.endArray;
                frontPtr   = tmp.frontPtr;
                backPtr    = tmp.backPtr;

                tmp.queueSize = 0;
                tmp.beginArray = nullptr;
                tmp.endArray = nullptr;
                tmp.frontPtr = nullptr;
                tmp.backPtr = nullptr;
            }

            return *this;
        }

        BufferArrayQueue(BufferArrayQueue<TYPE, ALLOCATOR>&& other) noexcept :
        allocator(std::move(other.allocator)),
        queueSize(other.queueSize),
        beginArray(other.beginArray),
        endArray(other.endArray),
        frontPtr(other.frontPtr),
        backPtr(other.backPtr)
        {
            other.queueSize = 0;
            other.beginArray = nullptr;
            other.endArray = nullptr;
            other.frontPtr = nullptr;
            other.backPtr = nullptr;
        }

        BufferArrayQueue<TYPE, ALLOCATOR>& operator = (BufferArrayQueue<TYPE, ALLOCATOR>&& other) noexcept
        {
            if (this == &other)
            {
                return *this;
            }

            destroyElements();
            if (beginArray != nullptr)
            {
                allocator.deallocate(beginArray, capacity());
            }

            queueSize = other.queueSize;
            beginArray = other.beginArray;
            endArray = other.endArray;
            frontPtr = other.frontPtr;
            backPtr = other.backPtr;

            other.queueSize = 0;
            other.beginArray = nullptr;
            other.endArray = nullptr;
            other.frontPtr = nullptr;
            other.backPtr = nullptr; // в исходнике здесь была опечатка: beginArray присваивался дважды

            return *this;
        }

        ~BufferArrayQueue()
        {
            destroyElements();
            if (beginArray != nullptr)
            {
                allocator.deallocate(beginArray, capacity());
            }
        }

        [[nodiscard]] inline bool empty() const noexcept
        {
            return queueSize == 0;
        }

        [[nodiscard]] inline size_type size() const noexcept
        {
            return queueSize;
        }

        [[nodiscard]] inline reference front()
        {
            if (queueSize > 0)
            {
                return *frontPtr;
            } else
            {
                throw std::out_of_range("Queue is empty");
            }
        }

        [[nodiscard]] inline const_reference front() const
        {
            if (queueSize > 0)
            {
                return *frontPtr;
            } else
            {
                throw std::out_of_range("Queue is empty");
            }
        }

        [[nodiscard]] inline reference back()
        {
            if (queueSize > 0)
            {
                return *backPtr;
            } else
            {
                throw std::out_of_range("Queue is empty");
            }
        }

        [[nodiscard]] inline const_reference back() const
        {
            if (queueSize > 0)
            {
                return *backPtr;
            } else
            {
                throw std::out_of_range("Queue is empty");
            }
        }

        void push(const_reference value)
        {
            constructBack(value);
        }

        void push(value_type&& value)
        {
            constructBack(std::move(value));
        }

        template<typename... Args>
        void emplace(Args&&... args)
        {
            constructBack(std::forward<Args>(args)...);
        }

        void pop()
        {
            if (queueSize > 0)
            {
                (*frontPtr).~value_type();
                --queueSize;
                frontPtr = nextPtr(frontPtr, beginArray, endArray);
                // При опустошении указатели не трогаем: следующий push
                // перезапускает очередь с начала буфера.
            }
        }

        void swap(BufferArrayQueue<TYPE, ALLOCATOR>& other) noexcept
        {
            std::swap(allocator,  other.allocator);
            std::swap(queueSize,  other.queueSize);
            std::swap(beginArray, other.beginArray);
            std::swap(endArray,   other.endArray);
            std::swap(frontPtr,   other.frontPtr);
            std::swap(backPtr,    other.backPtr);
        }

        [[nodiscard]] bool operator == (const BufferArrayQueue<TYPE, ALLOCATOR>& other) const
        {
            return compare(other) == 0;
        }

        [[nodiscard]] bool operator != (const BufferArrayQueue<TYPE, ALLOCATOR>& other) const
        {
            return compare(other) != 0;
        }

        [[nodiscard]] bool operator < (const BufferArrayQueue<TYPE, ALLOCATOR>& other) const
        {
            return compare(other) < 0;
        }

        [[nodiscard]] bool operator <= (const BufferArrayQueue<TYPE, ALLOCATOR>& other) const
        {
            return compare(other) <= 0;
        }

        [[nodiscard]] bool operator > (const BufferArrayQueue<TYPE, ALLOCATOR>& other) const
        {
            return compare(other) > 0;
        }

        [[nodiscard]] bool operator >= (const BufferArrayQueue<TYPE, ALLOCATOR>& other) const
        {
            return compare(other) >= 0;
        }

    private:

        // Единственная точка вставки: пустая очередь всегда перезапускается
        // с начала буфера — это устраняет все рассинхроны указателей на пустом состоянии.
        template<typename... Args>
        void constructBack(Args&&... args)
        {
            if (queueSize == 0)
            {
                if (beginArray == nullptr)
                {
                    beginArray = allocator.allocate(2);
                    endArray = beginArray + 2;
                }
                frontPtr = beginArray;
                backPtr = beginArray;
                new(backPtr) value_type(std::forward<Args>(args)...);
                queueSize = 1;
                return;
            }

            if (capacity() == queueSize)
            {
                reallocate();
            }

            // Сначала вычисляем слот-приёмник и строим объект в нём:
            // при броске конструктора состояние очереди не меняется.
            pointer next = (backPtr + 1 == endArray) ? beginArray : backPtr + 1;
            new(next) value_type(std::forward<Args>(args)...);
            backPtr = next;
            ++queueSize;
        }

        // Переезд в буфер вдвое больше. При неудаче — полный откат.
        void reallocate()
        {
            const size_type oldCapacity = capacity();
            const size_type newCapacity = oldCapacity * 2;
            if (newCapacity <= oldCapacity)
            {
                throw std::length_error("BufferArrayQueue: capacity overflow");
            }

            pointer workArray = allocator.allocate(newCapacity);
            pointer workIterator = workArray;
            pointer src = frontPtr;
            try
            {
                for (size_type idx = 0; idx < queueSize; ++idx, ++workIterator)
                {
                    new(workIterator) value_type(std::move(*src));
                    src = nextPtr(src, beginArray, endArray);
                }
            } catch (...)
            {
                // Откат: построенное в новом буфере — уничтожить.
                for (auto d = workArray; d != workIterator; ++d)
                {
                    (*d).~value_type();
                }
                allocator.deallocate(workArray, newCapacity);

                // В старом буфере уничтожаем перемещённые-из,
                // живой остаток остаётся во владении очереди.
                pointer moved = frontPtr;
                const size_type movedCount = static_cast<size_type>(workIterator - workArray);
                for (size_type idx = 0; idx < movedCount; ++idx)
                {
                    (*moved).~value_type();
                    moved = nextPtr(moved, beginArray, endArray);
                }
                frontPtr = moved;
                queueSize -= movedCount;
                throw;
            }

            // Перемещённые-из уничтожаем перед освобождением памяти.
            destroyElements();
            allocator.deallocate(beginArray, oldCapacity);

            beginArray = workArray;
            endArray = beginArray + newCapacity;
            frontPtr = beginArray;
            backPtr = frontPtr + queueSize - 1;
        }

        // Уничтожение queueSize элементов в порядке кольца от frontPtr.
        void destroyElements() noexcept
        {
            if (queueSize > 0 && beginArray != nullptr)
            {
                pointer iter = frontPtr;
                for (size_type idx = 0; idx < queueSize; ++idx)
                {
                    (*iter).~value_type();
                    iter = nextPtr(iter, beginArray, endArray);
                }
            }
        }

        // Шаг по кольцу.
        static pointer nextPtr(pointer p, pointer begin, pointer end)
        {
            return (p == end - 1) ? begin : p + 1;
        }

        // Лексикографическое сравнение: поэлементно, короткая очередь — "меньше" при равном префиксе.
        int compare(const BufferArrayQueue<TYPE, ALLOCATOR>& other) const
        {
            const size_type commonSize = queueSize < other.queueSize ? queueSize : other.queueSize;

            pointer left = frontPtr;
            pointer right = other.frontPtr;
            for (size_type idx = 0; idx < commonSize; ++idx)
            {
                if (*left < *right)
                {
                    return -1;
                }
                if (*right < *left)
                {
                    return 1;
                }
                left = nextPtr(left, beginArray, endArray);
                right = nextPtr(right, other.beginArray, other.endArray);
            }

            if (queueSize < other.queueSize)
            {
                return -1;
            }
            if (queueSize > other.queueSize)
            {
                return 1;
            }
            return 0;
        }

        [[nodiscard]] inline size_type capacity() const noexcept
        {
            return beginArray == nullptr ? size_type{0} : static_cast<size_type>(endArray - beginArray);
        }

        allocator_type allocator;
        size_type queueSize;
        pointer beginArray;
        pointer endArray;
        pointer frontPtr;
        pointer backPtr;
    };
}

#endif //THREADPOOL_BUFFER_ARRAY_QUEUE_H
