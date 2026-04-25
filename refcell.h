#ifndef REFCELL_H
#define REFCELL_H

#include <iostream>
#include <optional>
#include <stdexcept>
#include <memory>

class RefCellError : public std::runtime_error {
public:
    explicit RefCellError(const std::string& message) : std::runtime_error(message) {}
    virtual ~RefCellError() = default;
};

class BorrowError : public RefCellError {
public:
    explicit BorrowError(const std::string& message) : RefCellError(message) {}
};

class BorrowMutError : public RefCellError {
public:
    explicit BorrowMutError(const std::string& message) : RefCellError(message) {}
};

class DestructionError : public RefCellError {
public:
    explicit DestructionError(const std::string& message) : RefCellError(message) {}
};

template <typename T>
class RefCell {
private:
    struct State {
        T value;
        mutable int immutable_borrows;
        mutable bool mutable_borrow;
        
        explicit State(const T& val) : value(val), immutable_borrows(0), mutable_borrow(false) {}
        explicit State(T&& val) : value(std::move(val)), immutable_borrows(0), mutable_borrow(false) {}
    };
    
    std::shared_ptr<State> state;

public:
    class Ref;
    class RefMut;

    explicit RefCell(const T& initial_value) : state(std::make_shared<State>(initial_value)) {}
    
    explicit RefCell(T&& initial_value) : state(std::make_shared<State>(std::move(initial_value))) {}
    
    RefCell(const RefCell&) = delete;
    RefCell& operator=(const RefCell&) = delete;
    RefCell(RefCell&&) = delete;
    RefCell& operator=(RefCell&&) = delete;

    Ref borrow() const {
        if (state->mutable_borrow) {
            throw BorrowError("Cannot borrow immutably while mutably borrowed");
        }
        return Ref(state);
    }

    std::optional<Ref> try_borrow() const {
        if (state->mutable_borrow) {
            return std::nullopt;
        }
        return Ref(state);
    }

    RefMut borrow_mut() {
        if (state->mutable_borrow || state->immutable_borrows > 0) {
            throw BorrowMutError("Cannot borrow mutably while already borrowed");
        }
        return RefMut(state);
    }

    std::optional<RefMut> try_borrow_mut() {
        if (state->mutable_borrow || state->immutable_borrows > 0) {
            return std::nullopt;
        }
        return RefMut(state);
    }

    class Ref {
    private:
        std::shared_ptr<State> state;
        
        friend class RefCell;
        explicit Ref(std::shared_ptr<State> s) : state(s) {
            if (state) {
                state->immutable_borrows++;
            }
        }

    public:
        Ref() : state(nullptr) {}

        ~Ref() {
            if (state) {
                state->immutable_borrows--;
            }
        }

        const T& operator*() const {
            return state->value;
        }

        const T* operator->() const {
            return &(state->value);
        }

        Ref(const Ref& other) : state(other.state) {
            if (state) {
                state->immutable_borrows++;
            }
        }
        
        Ref& operator=(const Ref& other) {
            if (this != &other) {
                if (state) {
                    state->immutable_borrows--;
                }
                state = other.state;
                if (state) {
                    state->immutable_borrows++;
                }
            }
            return *this;
        }

        Ref(Ref&& other) noexcept : state(std::move(other.state)) {
            other.state = nullptr;
        }

        Ref& operator=(Ref&& other) noexcept {
            if (this != &other) {
                if (state) {
                    state->immutable_borrows--;
                }
                state = std::move(other.state);
                other.state = nullptr;
            }
            return *this;
        }
    };

    class RefMut {
    private:
        std::shared_ptr<State> state;
        
        friend class RefCell;
        explicit RefMut(std::shared_ptr<State> s) : state(s) {
            if (state) {
                state->mutable_borrow = true;
            }
        }

    public:
        RefMut() : state(nullptr) {}

        ~RefMut() {
            if (state) {
                state->mutable_borrow = false;
            }
        }

        T& operator*() {
            return state->value;
        }

        T* operator->() {
            return &(state->value);
        }

        RefMut(const RefMut&) = delete;
        RefMut& operator=(const RefMut&) = delete;

        RefMut(RefMut&& other) noexcept : state(std::move(other.state)) {
            other.state = nullptr;
        }

        RefMut& operator=(RefMut&& other) noexcept {
            if (this != &other) {
                if (state) {
                    state->mutable_borrow = false;
                }
                state = std::move(other.state);
                other.state = nullptr;
            }
            return *this;
        }
    };

    ~RefCell() noexcept(false) {
        if (state->immutable_borrows > 0 || state->mutable_borrow) {
            throw DestructionError("RefCell destroyed while borrows exist");
        }
    }
};

#endif // REFCELL_H
