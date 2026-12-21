module Language.Control.While (whileStatement, compileWhile) where

import Language.Minilang.Types (Code, Expr, Instruction(..), Stmt(..))
import Text.ParserCombinators.ReadP (ReadP, between)

whileStatement :: (String -> ReadP String) -> (String -> ReadP String) -> ReadP Expr -> ReadP [Stmt] -> ReadP Stmt
whileStatement keyword symbol expression block = do
    _ <- keyword "while"
    condition <- between (symbol "(") (symbol ")") expression
    body <- block
    pure (While condition body)

compileWhile :: (Expr -> Either String Code) -> ([Stmt] -> Either String Code) -> Expr -> [Stmt] -> Either String Code
compileWhile compileExpression compileBlock condition body = do
    conditionCode <- compileExpression condition
    bodyCode <- compileBlock body
    pure (conditionCode
        ++ [JumpIfFalse (length bodyCode + 1)]
        ++ bodyCode
        ++ [Jump (negate (length conditionCode + length bodyCode + 2))])