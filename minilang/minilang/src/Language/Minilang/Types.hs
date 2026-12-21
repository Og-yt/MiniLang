module Language.Minilang.Types
    ( Value(..)
    , Expr(..)
    , UnaryOp(..)
    , BinOp(..)
    , Stmt(..)
    , Instruction(..)
    , Program
    , Code
    , Stack
    , VarIndex
    , SymbolTable
    ) where

import qualified Data.Map.Strict as Map

data Value
    = VInt Integer
    | VBool Bool
    | VArray [Integer]
    | VString String
    deriving (Eq, Show)

data Expr
    = IntLiteral Integer
    | BoolLiteral Bool
    | StringLiteral String
    | Variable String
    | Index Expr Expr
    | Length Expr
    | StringLength Expr
    | StringCompare Expr Expr
    | StringConcat Expr Expr
    | StringReverseCharacter Expr Expr
    | StringReverse Expr
    | Unary UnaryOp Expr
    | Binary BinOp Expr Expr
    deriving (Eq, Show)

data UnaryOp = Negate | Not
    deriving (Eq, Show)

data BinOp
    = Add | Subtract | Multiply | Divide
    | Equal | NotEqual | Less | LessEqual | Greater | GreaterEqual
    | And | Or
    deriving (Eq, Show)

data Stmt
    = Declare String Expr
    | Assign String Expr
    | Print Expr
    | If Expr [Stmt] [Stmt]
    | While Expr [Stmt]
    | For Stmt Expr Stmt [Stmt]

    -- Array<int> arr = [5,3,1,2,4];
    | ArrayDeclare String [Expr]

    -- Array element assignment: arr[0] = 5;
    | ArrayAssign String Expr Expr
    deriving (Eq, Show)

data Instruction
    = PushInt Integer
    | PushBool Bool
    | PushString String
    | Load VarIndex
    | DeclareVar VarIndex
    | Store VarIndex
    | ApplyUnary UnaryOp
    | ApplyBinary BinOp
    | PrintValue
    | BuildArray Int
    | IndexArray
    | StoreIndex VarIndex
    | ArrayLen
    | StrLen
    | StrCmp
    | StrCat
    | Strrchr
    | StrRev
    | Jump Int
    | JumpIfFalse Int
    | Halt
    deriving (Eq, Show)

type Program = [Stmt]
type Code = [Instruction]
type Stack = [Value]
type VarIndex = Int
type SymbolTable = Map.Map String VarIndex