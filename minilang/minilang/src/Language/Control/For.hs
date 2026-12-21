module Language.Control.For (forStatement, compileFor) where

import Language.Control.While (compileWhile)
import Language.Minilang.Types (Code, Expr, Stmt(..))
import Text.ParserCombinators.ReadP (ReadP)

forStatement ::
    (String -> ReadP String)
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

compileFor ::
    (Expr -> Either String Code)
    -> ([Stmt] -> Either String Code)
    -> Stmt
    -> Expr
    -> Stmt
    -> [Stmt]
    -> Either String Code

compileFor compileExpression compileBlock initial condition update body = do
    initialCode <- compileBlock [initial]
    loopCode <- compileWhile
        compileExpression
        compileBlock
        condition
        (body ++ [update])

    pure (initialCode ++ loopCode)
