Refactoring roadmap

    Extract compiler context: Done

    Replace global variables with a Compiler structure. Pass it into functions.

    Introduce proper scopes and symbols

    Replace the AST-pointer-based symbol lookup with explicit scope structures.

    Introduce a type system

    Replace string types with Type *. Add type checking for existing integer operations.

    Separate expressions and statements

    Split do_compile() into smaller, independently testable functions.

    Separate semantic analysis from code generation

    Resolve identifiers and types before generating assembly.

    Introduce an intermediate representation

    Stop generating assembly directly from AST nodes.

    Add optimization passes

    Start with constant folding and dead code elimination.

    Improve the backend

    Introduce proper stack-frame layout, register allocation, and target-specific lowering.