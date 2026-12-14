module Language.Minilang.Error (whileSyntaxError, forSyntaxError) where

import Control.Monad (void)
import Language.Control.For (forStatement)
import Language.Control.While (whileStatement)
import Language.Minilang.Types (Expr, Stmt)
import Text.ParserCombinators.ReadP
    ( ReadP, between, eof, look, many, pfail, readP_to_S, skipSpaces, (+++) )

whileSyntaxError ::
    (String -> ReadP String)
    -> (String -> ReadP String)
    -> ReadP Stmt
    -> ReadP String
    -> ReadP Expr
    -> ReadP Stmt
    -> ReadP [Stmt]
    -> String
    -> Maybe String

forSyntaxError ::
    (String -> ReadP String)
    -> (String -> ReadP String)
    -> ReadP Stmt
    -> ReadP String
    -> ReadP Expr
    -> ReadP Stmt
    -> ReadP [Stmt]
    -> String
    -> Maybe String

ifSyntaxError ::
    (String -> ReadP String)
    -> (String -> ReadP String)
    -> ReadP Stmt
    -> ReadP String
    -> ReadP Expr
    -> ReadP a1
    -> ReadP a2
    -> String
    -> Maybe String

whileSyntaxError keyword symbol declaration identifier expression statement block source
    | null (readP_to_S (skipSpaces *> search) source) = Nothing
    | otherwise = Just "Syntax error: invalid while statement"
    where
        search = many statement *> (invalidWhile +++ nestedWhile +++ nestedIf +++ nestedElse +++ nestedFor)

        invalidWhile = do
            _ <- keyword "while"
            rest <- look
            case rest of
                '=':_ -> pfail
                '(':_ -> do
                    _ <- symbol "("
                    condition <- look
                    if null (readP_to_S (expression <* symbol ")") condition)
                        then pure ()
                        else do
                            _ <- expression
                            _ <- symbol ")"
                            body <- look
                            case body of
                                '{':_ -> void (symbol "{" *> many statement <* eof)
                                _ -> pure ()
                _ -> pure ()

        diagnosticBlock = symbol "{" *> search *> pure []
        nestedWhile = void (whileStatement keyword symbol expression diagnosticBlock)
        nestedIf = void (keyword "if" *> between (symbol "(") (symbol ")") expression *> diagnosticBlock)
        nestedElse = void (keyword "if" *> between (symbol "(") (symbol ")") expression
            *> block *> keyword "else" *> diagnosticBlock)
        nestedFor = void (forStatement keyword symbol declaration identifier expression diagnosticBlock)

forSyntaxError keyword symbol declaration identifier expression statement block source
    | null (readP_to_S (skipSpaces *> search) source) = Nothing
    | otherwise = Just "Syntax error: invalid for statement"
    where
        search = many statement *> (invalidFor +++ nestedWhile +++ nestedFor +++ nestedIf +++ nestedElse)

        invalidFor = do
            _ <- keyword "for"
            rest <- look
            case rest of
                '=':_ -> pfail
                '(':_ -> do
                    _ <- symbol "("
                    condition <- look
                    if null (readP_to_S (expression <* symbol ")") condition)
                        then pure ()
                        else do
                            _ <- expression
                            _ <- symbol ")"
                            body <- look
                            case body of
                                '{':_ -> void (symbol "{" *> many statement <* eof)
                                _ -> pure ()
                _ -> pure ()

        diagnosticBlock = symbol "{" *> search *> pure []
        nestedWhile = void (whileStatement keyword symbol expression diagnosticBlock)
        nestedIf = void (keyword "if" *> between (symbol "(") (symbol ")") expression *> diagnosticBlock)
        nestedElse = void (keyword "if" *> between (symbol "(") (symbol ")") expression
            *> block *> keyword "else" *> diagnosticBlock)
        nestedFor = void (forStatement keyword symbol declaration identifier expression diagnosticBlock)

ifSyntaxError keyword symbol declaration identifier expression statement block source
    | null (readP_to_S (skipSpaces *> search) source) = Nothing
    | otherwise = Just "Syntax error: invalid for statement"
    where   
        search = many statement *> (invalidIf +++ nestedWhile +++ nestedFor +++ nestedIf +++ nestedElse)

        invalidIf = do
            _ <- keyword "if"
            rest <- look
            case rest of
                '=':_ -> pfail
                '(':_ -> do
                    _ <- symbol "("
                    condition <- look
                    if null (readP_to_S (expression <* symbol ")") condition)
                        then pure ()
                        else do
                            _ <- expression
                            _ <- symbol ")"
                            body <- look
                            case body of
                                '{':_ -> void (symbol "{" *> many statement <* eof)
                                _ -> pure ()
                _ -> pure ()

        diagnosticBlock = symbol "{" *> search *> pure []
        nestedWhile = void (whileStatement keyword symbol expression diagnosticBlock)
        nestedIf = void (keyword "if" *> between (symbol "(") (symbol ")") expression *> diagnosticBlock)
        nestedElse = void (keyword "if" *> between (symbol "(") (symbol ")") expression
            *> block *> keyword "else" *> diagnosticBlock)
        nestedFor = void (forStatement keyword symbol declaration identifier expression diagnosticBlock)