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
statementUsesString (ArrayDeclare _ values) = any expressionUsesString values
statementUsesString (ArrayAssign _ position value) =
    expressionUsesString position || expressionUsesString value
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
expressionUsesArray (StringLiteral _) = False
expressionUsesArray (Variable _) = False
expressionUsesArray (Index _ _) = True
expressionUsesArray (Length _) = True
expressionUsesArray (StringLength value) = expressionUsesArray value
expressionUsesArray (StringCompare left right) = expressionUsesArray left || expressionUsesArray right
expressionUsesArray (StringConcat left right) = expressionUsesArray left || expressionUsesArray right
expressionUsesArray (StringReverseCharacter value character) =
    expressionUsesArray value || expressionUsesArray character
expressionUsesArray (StringReverse value) = expressionUsesArray value
expressionUsesArray (Unary _ value) = expressionUsesArray value
expressionUsesArray (Binary _ left right) = expressionUsesArray left || expressionUsesArray right

expressionUsesString (IntLiteral _) = False
expressionUsesString (BoolLiteral _) = False
expressionUsesString (StringLiteral _) = True
expressionUsesString (Variable _) = False
expressionUsesString (Index array position) = expressionUsesString array || expressionUsesString position
expressionUsesString (Length value) = expressionUsesString value
expressionUsesString (StringLength _) = True
expressionUsesString (StringCompare _ _) = True
expressionUsesString (StringConcat _ _) = True
expressionUsesString (StringReverseCharacter _ _) = True
expressionUsesString (StringReverse _) = True
expressionUsesString (Unary _ value) = expressionUsesString value
expressionUsesString (Binary _ left right) = expressionUsesString left || expressionUsesString right
