#ifndef THREADPOOL_VECTOR_QUEUE_H
#define THREADPOOL_VECTOR_QUEUE_H

#include <stdexcept>
#include <cstdint>
#include <memory>
#include <utility>
#include <initializer_list>

namespace th_pool
{
    template<typename TYPE, typename ALLOCATOR = std::allocator<TYPE>>
    class VectorQueue {
    public:

        using value_type      = TYPE;
        using size_type       = std::uint64_t;
        using difference_type = std::int64_t;
        using allocator_type  = ALLOCATOR;
        using reference       = TYPE &;
        using const_reference = const TYPE &;
        using pointer         = TYPE *;
        using const_pointer   = const TYPE *;

        VectorQueue(allocator_type allocator_ = allocator_type()) :
                allocator(allocator_),
                queueSize{},
                beginArray{}, endArray{},
                frontPtr{}, backPtr{} {}

        explicit VectorQueue(const_reference value, allocator_type allocator_ = allocator_type()) :
                allocator(allocator_),
                queueSize{},
                beginArray{}, endArray{},
                frontPtr{}, backPtr{} {
            // Если конструктор элемента бросит — объекта не было, деструктор звать нельзя.
            beginArray = allocator.allocate(1);
            try {
                new(beginArray) value_type(value);
            } catch (...) {
                allocator.deallocate(beginArray, 1);
                beginArray = nullptr;
                throw;
            }
            queueSize = 1;
            endArray  = beginArray + 1;
            frontPtr  = beginArray;
            backPtr   = frontPtr;
        }

        VectorQueue(std::initializer_list<value_type> list, allocator_type allocator_ = allocator_type()) :
                allocator(allocator_),
                queueSize{},
                beginArray{}, endArray{},
                frontPtr{}, backPtr{} {
            if (list.empty()) {
                return; // пустой список — пустая очередь, без указателя "перед началом"
            }

            beginArray = allocator.allocate(list.size());
            pointer dst = beginArray;
            try {
                for (const value_type &item : list) {
                    new(dst) value_type(item);
                    ++dst;
                }
            } catch (...) {
                finishFailedConstruction(dst);
            }

            queueSize = list.size();
            endArray  = beginArray + queueSize;
            frontPtr  = beginArray;
            backPtr   = endArray - 1;
        }

        template<typename ITERATOR>
        VectorQueue(ITERATOR begin, ITERATOR end, allocator_type allocator_ = allocator_type()) :
                allocator(allocator_),
                queueSize{},
                beginArray{}, endArray{},
                frontPtr{}, backPtr{} {
            difference_type distance{0};
            for (ITERATOR iter = begin; iter != end; ++iter) {
                ++distance;
            }

            // Пустой диапазон теперь допустим: получаем пустую очередь, а не исключение.
            if (distance == 0) {
                return;
            }

            beginArray = allocator.allocate(static_cast<size_type>(distance));
            pointer dst = beginArray;
            try {
                for (ITERATOR iter = begin; iter != end; ++iter) {
                    new(dst) value_type(*iter);
                    ++dst;
                }
            } catch (...) {
                finishFailedConstruction(dst);
            }

            queueSize = static_cast<size_type>(distance);
            endArray  = beginArray + queueSize;
            frontPtr  = beginArray;
            backPtr   = endArray - 1;
        }

        VectorQueue(const VectorQueue &other) :
                allocator(std::allocator_traits<ALLOCATOR>::select_on_container_copy_construction(other.allocator)),
                queueSize{},
                beginArray{}, endArray{},
                frontPtr{}, backPtr{} {
            if (other.queueSize == 0) {
                return;
            }

            beginArray = allocator.allocate(other.queueSize);
            pointer dst = beginArray;
            try {
                for (pointer src = other.frontPtr; src != other.backPtr + 1; ++src, ++dst) {
                    new(dst) value_type(*src);
                }
            } catch (...) {
                finishFailedConstruction(dst);
            }

            queueSize = other.queueSize;
            endArray  = beginArray + queueSize;
            frontPtr  = beginArray;
            backPtr   = endArray - 1;
        }

        // Copy-and-swap: сильная гарантия исключений, самоприсваивание безопасно.
        VectorQueue &operator=(const VectorQueue &other) {
            VectorQueue tmp(other);
            swap(tmp);
            return *this;
        }

        VectorQueue(VectorQueue &&other) noexcept :
                allocator(std::move(other.allocator)),
                queueSize(other.queueSize),
                beginArray(other.beginArray),
                endArray(other.endArray),
                frontPtr(other.frontPtr),
                backPtr(other.backPtr) {
            other.queueSize = 0;
            other.beginArray = nullptr;
            other.endArray   = nullptr;
            other.frontPtr   = nullptr;
            other.backPtr    = nullptr;
        }

        VectorQueue &operator=(VectorQueue &&other) noexcept {
            if (this == &other) {
                return *this;
            }
            clearAndDeallocate();
            allocator = std::move(other.allocator);
            queueSize  = other.queueSize;
            beginArray = other.beginArray;
            endArray   = other.endArray;
            frontPtr   = other.frontPtr;
            backPtr    = other.backPtr;

            other.queueSize = 0;
            other.beginArray = nullptr;
            other.endArray   = nullptr;
            other.frontPtr   = nullptr;
            other.backPtr    = nullptr;
            return *this;
        }

        ~VectorQueue() // без virtual: value-тип, наследование не предполагается
        {
            clearAndDeallocate();
        }

        [[nodiscard]] bool empty() const noexcept {
            return queueSize == 0;
        }

        [[nodiscard]] size_type size() const noexcept {
            return queueSize;
        }

        [[nodiscard]] reference front() {
            if (queueSize == 0) {
                throw std::out_of_range("Queue is empty");
            }
            return *frontPtr;
        }

        [[nodiscard]] const_reference front() const {
            if (queueSize == 0) {
                throw std::out_of_range("Queue is empty");
            }
            return *frontPtr;
        }

        [[nodiscard]] reference back() {
            if (queueSize == 0) {
                throw std::out_of_range("Queue is empty");
            }
            return *backPtr;
        }

        [[nodiscard]] const_reference back() const {
            if (queueSize == 0) {
                throw std::out_of_range("Queue is empty");
            }
            return *backPtr;
        }

        void push(const_reference value) {
            constructBack(value);
        }

        void push(value_type &&value) {
            constructBack(std::move(value));
        }

        // Аргументы пересылаем без лишних копий.
        template<typename... Args>
        void emplace(Args &&...args) {
            constructBack(std::forward<Args>(args)...);
        }

        void pop() {
            if (queueSize > 0) {
                frontPtr->~value_type();
                ++frontPtr;
                --queueSize;
            }
        }

        void swap(VectorQueue &other) noexcept {
            std::swap(allocator,  other.allocator);
            std::swap(queueSize,  other.queueSize);
            std::swap(beginArray, other.beginArray);
            std::swap(endArray,   other.endArray);
            std::swap(frontPtr,   other.frontPtr);
            std::swap(backPtr,    other.backPtr);
        }

        // Все сравнения — константные и через один лексикографический компаратор.
        [[nodiscard]] bool operator==(const VectorQueue &other) const {
            return compare(other) == 0;
        }

        [[nodiscard]] bool operator!=(const VectorQueue &other) const {
            return compare(other) != 0;
        }

        [[nodiscard]] bool operator<(const VectorQueue &other) const {
            return compare(other) < 0;
        }

        [[nodiscard]] bool operator<=(const VectorQueue &other) const {
            return compare(other) <= 0;
        }

        [[nodiscard]] bool operator>(const VectorQueue &other) const {
            return compare(other) > 0;
        }

        [[nodiscard]] bool operator>=(const VectorQueue &other) const {
            return compare(other) >= 0;
        }

    private:

        // Центральная точка роста: вызывается перед вставкой, когда хвост упёрся в endArray.
        template<typename... Args>
        void constructBack(Args &&...args) {
            if (beginArray == nullptr) {
                beginArray = allocator.allocate(1);
                endArray   = beginArray + 1;
                frontPtr   = beginArray;
                backPtr    = beginArray;
            } else if (queueSize == 0) {
                // Очередь пуста — весь буфер свободен, просто начинаем с начала.
                frontPtr = beginArray;
                backPtr  = beginArray;
            }

            if (backPtr + 1 == endArray && queueSize > 0) {
                ensureBackCapacity(); // бросает исключения, не портя состояние
            }

            if (queueSize == 0) {
                new(frontPtr) value_type(std::forward<Args>(args)...);
                backPtr = frontPtr;
                queueSize = 1;
            } else {
                pointer next = backPtr + 1;
                new(next) value_type(std::forward<Args>(args)...);
                backPtr = next;
                ++queueSize;
            }
        }

        // Варианты: компактация на месте (слоты перед frontPtr пусты) или переезд в буфер вдвое больше.
        void ensureBackCapacity() {
            const difference_type buffer = frontPtr - beginArray;
            if (buffer > 0) {
                compact(static_cast<size_type>(buffer));
                return;
            }

            const difference_type capacity = endArray - beginArray;
            const difference_type newCapacity = capacity * 2;
            if (newCapacity <= capacity) { // защита от переполнения
                throw std::length_error("VectorQueue: capacity overflow");
            }

            pointer workArray = allocator.allocate(static_cast<size_type>(newCapacity));
            pointer workIterator = workArray;
            try {
                for (pointer iter = frontPtr; iter != backPtr + 1; ++iter, ++workIterator) {
                    new(workIterator) value_type(std::move(*iter));
                }
            } catch (...) {
                // Откат: построенное в новом буфере — уничтожить.
                destroyRange(workArray, workIterator);
                allocator.deallocate(workArray, static_cast<size_type>(newCapacity));
                // В старом буфере уничтожаем перемещённые-из элементы,
                // неперемещённые остаются жить: [iter, backPtr + 1).
                destroyRange(frontPtr, frontPtr + (workIterator - workArray));
                frontPtr = frontPtr + (workIterator - workArray);
                queueSize = static_cast<size_type>(backPtr + 1 - frontPtr);
                throw;
            }

            destroyRange(frontPtr, backPtr + 1); // все перемещённые-из
            allocator.deallocate(beginArray, static_cast<size_type>(capacity));
            beginArray = workArray;
            endArray   = beginArray + newCapacity;
            frontPtr   = beginArray;
            backPtr    = frontPtr + queueSize - 1;
        }

        // Сдвиг живых элементов в начало буфера.
        // Каждый слот-приёмник пуст (освобождён pop или ещё не достигнут), поэтому
        // везде placement-new, а не присваивание по уничтоженным/перемещённым объектам.
        void compact(size_type buffer) {
            size_type idx = 0;
            try {
                for (; idx < queueSize; ++idx) {
                    pointer dest = beginArray + idx;
                    pointer src  = dest + buffer;
                    new(dest) value_type(std::move(*src));
                    src->~value_type();
                }
            } catch (...) {
                // Откат: построенное — уничтожить, сбойный источник — уничтожить,
                // живой остаток — [buffer + idx + 1, backPtr + 1).
                destroyRange(beginArray, beginArray + idx);
                (beginArray + buffer + idx)->~value_type();
                frontPtr = beginArray + buffer + idx + 1;
                queueSize -= idx + 1;
                throw;
            }

            frontPtr = beginArray;
            backPtr  = beginArray + queueSize - 1;
        }

        void clearAndDeallocate() noexcept {
            if (beginArray != nullptr) {
                destroyRange(frontPtr, backPtr + 1);
                allocator.deallocate(beginArray, static_cast<size_type>(endArray - beginArray));
                queueSize  = 0;
                beginArray = nullptr;
                endArray   = nullptr;
                frontPtr   = nullptr;
                backPtr    = nullptr;
            }
        }

        static void destroyRange(pointer first, pointer last) noexcept {
            for (; first != last; ++first) {
                first->~value_type();
            }
        }

        // Откат конструктора при неудачном копировании элементов: объект остаётся пустым.
        void finishFailedConstruction(pointer constructedEnd) {
            destroyRange(beginArray, constructedEnd);
            allocator.deallocate(beginArray, queueSize);
            beginArray = endArray = frontPtr = backPtr = nullptr;
            throw;
        }

        // Лексикографическое сравнение: поэлементно, короткая очередь — "меньше" при равном префиксе.
        int compare(const VectorQueue &other) const {
            const size_type commonSize = queueSize < other.queueSize ? queueSize : other.queueSize;
            for (size_type idx = 0; idx < commonSize; ++idx) {
                if (frontPtr[idx] < other.frontPtr[idx]) {
                    return -1;
                }
                if (other.frontPtr[idx] < frontPtr[idx]) {
                    return 1;
                }
            }
            if (queueSize < other.queueSize) {
                return -1;
            }
            if (queueSize > other.queueSize) {
                return 1;
            }
            return 0;
        }

        allocator_type allocator;
        size_type      queueSize;
        pointer        beginArray;
        pointer        endArray;
        pointer        frontPtr;
        pointer        backPtr;
    };

}
#endif //THREADPOOL_VECTOR_QUEUE_H
