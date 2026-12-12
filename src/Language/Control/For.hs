module Language.Control.For (forStatement, compileFor) where

import Language.Minilang.Types (Code, Expr, Instruction(..), Stmt(..))
import Text.ParserCombinators.ReadP (ReadP, between)

forStatement
    :: (String -> ReadP String)
    -> (String -> ReadP String)
    -> ReadP Stmt
    -> ReadP String
    -> ReadP Expr
    -> ReadP [Stmt]
    -> ReadP Stmt

forStatement keyword symbol declaration identifier expression block = do
    _ <- keyword "for"
    _ <- symbol "("
    initial <- declaration
    condition <- expression
    _ <- symbol ";"
    name <- identifier
    _ <- symbol "="
    value <- expression
    _ <- symbol ")"
    body <- block
    pure (For initial condition (Assign name value) body)
    
