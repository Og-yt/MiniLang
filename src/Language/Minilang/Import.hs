module Language.Minilang.Import
    ( validateImport
    , statementUsesArray
    , statementUsesString
    ) where

import Language.Minilang.Types (Expr(..), Stmt(..))

validateImport :: String -> Either String ()
validateImport "Array" = Right ()
validateImport "String" = Right ()
validateImport name = Left ("Compile error: unknown module '" ++ name ++ "'")

statementUsesArray :: Stmt -> Bool
statementUsesString :: Stmt -> Bool

-- Array
statementUsesArray (Declare _ value) = expressionUsesArray value
statementUsesArray (Assign _ value) = expressionUsesArray value
statementUsesArray (Print value) = expressionUsesArray value
statementUsesArray (ArrayDeclare _ _) = True
statementUsesArray (ArrayAssign _ _ _) = True
statementUsesArray (If condition yes no) =
    expressionUsesArray condition || any statementUsesArray (yes ++ no)
statementUsesArray (While condition body) =
    expressionUsesArray condition || any statementUsesArray body
statementUsesArray (For initial condition update body) =
    statementUsesArray initial || expressionUsesArray condition
        || statementUsesArray update || any statementUsesArray body

-- String
statementUsesString (Declare _ value) = expressionUsesString value
statementUsesString (Assign _ value) = expressionUsesString value
statementUsesString (Print value) = expressionUsesString value
statementUsesString (ArrayDeclare _ _) = False
statementUsesString (ArrayAssign _ _ _) = False
statementUsesString (If condition yes no) =
    expressionUsesString condition || any statementUsesString (yes ++ no)
statementUsesString (While condition body) =
    expressionUsesString condition || any statementUsesString body
statementUsesString (For initial condition update body) =
    statementUsesString initial || expressionUsesString condition
        || statementUsesString update || any statementUsesString body

expressionUsesArray :: Expr -> Bool
expressionUsesString :: Expr -> Bool
expressionUsesArray (IntLiteral _) = False
expressionUsesArray (BoolLiteral _) = False
expressionUsesArray (Variable _) = False
expressionUsesArray (Index _ _) = True
expressionUsesArray (Length _) = True
expressionUsesArray (Unary _ value) = expressionUsesArray value
expressionUsesArray (Binary _ left right) =
    expressionUsesArray left || expressionUsesArray right

expressionUsesString (IntLiteral _) = False
expressionUsesString (BoolLiteral _) = False
expressionUsesString (Variable _) = False
expressionUsesString (Index _ _) = False
expressionUsesString (Length _) = False
expressionUsesString (Unary _ value) = expressionUsesString value
expressionUsesString (Binary _ left right) =
    expressionUsesString left || expressionUsesString right
