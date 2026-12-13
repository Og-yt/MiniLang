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
    deriving (Eq, Show)

data Expr
    = IntLiteral Integer
    | BoolLiteral Bool
    | Variable String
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
    deriving (Eq, Show)

data Instruction
    = PushInt Integer
    | PushBool Bool
    | Load VarIndex
    | DeclareVar VarIndex
    | Store VarIndex
    | ApplyUnary UnaryOp
    | ApplyBinary BinOp
    | PrintValue
    | Jump Int
    | JumpIfFalse Int
    | Halt
    deriving (Eq, Show)

type Program = [Stmt]
type Code = [Instruction]
type Stack = [Value]
type VarIndex = Int
type SymbolTable = Map.Map String VarIndex