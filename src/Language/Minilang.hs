module Language.Minilang
    ( Value(..)
    , runSource
    ) where

import Data.Char (isAlpha, isAlphaNum, isDigit)
import Text.ParserCombinators.ReadP
    ( ReadP
    , between
    , chainl1
    , eof
    , look
    , many
    , munch1
    , pfail
    , readP_to_S
    , satisfy
    , skipSpaces
    , string
    , (<++)
    )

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
    deriving (Eq, Show)

data Instruction
    = PushInt Integer
    | PushBool Bool
    | Load String
    | DeclareVar String
    | Store String
    | ApplyUnary UnaryOp
    | ApplyBinary BinOp
    | PrintValue
    | Jump Int
    | JumpIfFalse Int
    | Halt
    deriving (Eq, Show)

type Program = [Stmt]
type Code = [Instruction]
type Environment = [(String, Value)]
type Stack = [Value]

runSource :: String -> Either String [Value]
runSource source = do
    statements <- parseProgram source
    code <- compileProgram statements
    execute code

parseProgram :: String -> Either String Program
parseProgram source =
    case [program | (program, "") <- readP_to_S (skipSpaces *> many statement <* eof) source] of
        [] -> Left "Syntax error: could not parse the program"
        programs -> Right (last programs)

symbol :: String -> ReadP String
symbol text = string text <* skipSpaces

keyword :: String -> ReadP String
keyword word = do
    _ <- string word
    rest <- look
    case rest of
        next:_ | isAlphaNum next || next == '_' -> pfail
        _ -> skipSpaces >> pure word

identifier :: ReadP String
identifier = do
    first <- satisfy (\c -> isAlpha c || c == '_')
    rest <- munch1OrEmpty (\c -> isAlphaNum c || c == '_')
    skipSpaces
    pure (first : rest)

munch1OrEmpty :: (Char -> Bool) -> ReadP String
munch1OrEmpty predicate = do
    rest <- munch1 predicate <++ pure ""
    pure rest

integer :: ReadP Integer
integer = do
    digits <- munch1 isDigit
    skipSpaces
    pure (read digits)

statement :: ReadP Stmt
statement =
    declaration
    <++ printStatement
    <++ ifStatement
    <++ whileStatement
    <++ assignment

declaration :: ReadP Stmt
declaration = do
    _ <- keyword "let"
    name <- identifier
    _ <- symbol "="
    value <- expression
    _ <- symbol ";"
    pure (Declare name value)

assignment :: ReadP Stmt
assignment = do
    name <- identifier
    _ <- symbol "="
    value <- expression
    _ <- symbol ";"
    pure (Assign name value)

printStatement :: ReadP Stmt
printStatement = do
    _ <- keyword "print"
    value <- between (symbol "(") (symbol ")") expression
    _ <- symbol ";"
    pure (Print value)

ifStatement :: ReadP Stmt
ifStatement = do
    _ <- keyword "if"
    condition <- between (symbol "(") (symbol ")") expression
    yes <- block
    no <- (keyword "else" >> block) <++ pure []
    pure (If condition yes no)

whileStatement :: ReadP Stmt
whileStatement = do
    _ <- keyword "while"
    condition <- between (symbol "(") (symbol ")") expression
    body <- block
    pure (While condition body)

block :: ReadP [Stmt]
block = between (symbol "{") (symbol "}") (many statement)

expression :: ReadP Expr
expression = chainl1 conjunction (Binary Or <$ symbol "||")

conjunction :: ReadP Expr
conjunction = chainl1 comparison (Binary And <$ symbol "&&")

comparison :: ReadP Expr
comparison = chainl1 additive comparisonOperator

comparisonOperator :: ReadP (Expr -> Expr -> Expr)
comparisonOperator =
    (Binary Equal <$ symbol "==")
    <++ (Binary NotEqual <$ symbol "!=")
    <++ (Binary LessEqual <$ symbol "<=")
    <++ (Binary GreaterEqual <$ symbol ">=")
    <++ (Binary Less <$ symbol "<")
    <++ (Binary Greater <$ symbol ">")

additive :: ReadP Expr
additive = chainl1 multiplicative
    ((Binary Add <$ symbol "+") <++ (Binary Subtract <$ symbol "-"))

multiplicative :: ReadP Expr
multiplicative = chainl1 unary
    ((Binary Multiply <$ symbol "*") <++ (Binary Divide <$ symbol "/"))

unary :: ReadP Expr
unary =
    (symbol "!" *> (Unary Not <$> unary))
    <++ (symbol "-" *> (Unary Negate <$> unary))
    <++ atom

atom :: ReadP Expr
atom =
    (BoolLiteral True <$ keyword "true")
    <++ (BoolLiteral False <$ keyword "false")
    <++ (IntLiteral <$> integer)
    <++ (Variable <$> identifier)
    <++ between (symbol "(") (symbol ")") expression

compileProgram :: Program -> Either String Code
compileProgram statements = do
    body <- compileBlock statements
    pure (body ++ [Halt])

compileBlock :: [Stmt] -> Either String Code
compileBlock statements = concat <$> mapM compileStatement statements

compileStatement :: Stmt -> Either String Code
compileStatement (Declare name value) = do
    compiled <- compileExpression value
    pure (compiled ++ [DeclareVar name])
compileStatement (Assign name value) = do
    compiled <- compileExpression value
    pure (compiled ++ [Store name])
compileStatement (Print value) = do
    compiled <- compileExpression value
    pure (compiled ++ [PrintValue])
compileStatement (If condition yes no) = do
    conditionCode <- compileExpression condition
    yesCode <- compileBlock yes
    noCode <- compileBlock no
    pure (conditionCode
        ++ [JumpIfFalse (length yesCode + 1)]
        ++ yesCode
        ++ [Jump (length noCode)]
        ++ noCode)
compileStatement (While condition body) = do
    conditionCode <- compileExpression condition
    bodyCode <- compileBlock body
    pure (conditionCode
        ++ [JumpIfFalse (length bodyCode + 1)]
        ++ bodyCode
        ++ [Jump (negate (length conditionCode + length bodyCode + 2))])

compileExpression :: Expr -> Either String Code
compileExpression (IntLiteral value) = Right [PushInt value]
compileExpression (BoolLiteral value) = Right [PushBool value]
compileExpression (Variable name) = Right [Load name]
compileExpression (Unary operator value) = do
    compiled <- compileExpression value
    pure (compiled ++ [ApplyUnary operator])
compileExpression (Binary operator left right) = do
    leftCode <- compileExpression left
    rightCode <- compileExpression right
    pure (leftCode ++ rightCode ++ [ApplyBinary operator])

execute :: Code -> Either String [Value]
execute code = run 0 [] [] []
  where
    run :: Int -> Stack -> Environment -> [Value] -> Either String [Value]
    run pc stack environment output
        | pc < 0 || pc >= length code = Left "Runtime error: program counter out of bounds"
        | otherwise =
            case code !! pc of
                Halt -> Right (reverse output)
                PushInt value -> run (pc + 1) (VInt value : stack) environment output
                PushBool value -> run (pc + 1) (VBool value : stack) environment output
                Load name ->
                    case lookup name environment of
                        Nothing -> Left ("Runtime error: undefined variable '" ++ name ++ "'")
                        Just value -> run (pc + 1) (value : stack) environment output
                DeclareVar name ->
                    case stack of
                        value:remaining
                            | name `elem` map fst environment ->
                                Left ("Runtime error: variable '" ++ name ++ "' is already declared")
                            | otherwise ->
                                run (pc + 1) remaining ((name, value) : environment) output
                        [] -> Left "Runtime error: stack underflow during declaration"
                Store name ->
                    case (stack, lookup name environment) of
                        (value:remaining, Just _) ->
                            run (pc + 1) remaining (update name value environment) output
                        (_:_, Nothing) ->
                            Left ("Runtime error: assignment to undefined variable '" ++ name ++ "'")
                        ([], _) -> Left "Runtime error: stack underflow during assignment"
                ApplyUnary operator ->
                    case stack of
                        value:remaining -> do
                            result <- applyUnary operator value
                            run (pc + 1) (result : remaining) environment output
                        [] -> Left "Runtime error: stack underflow during unary operation"
                ApplyBinary operator ->
                    case stack of
                        right:left:remaining -> do
                            result <- applyBinary operator left right
                            run (pc + 1) (result : remaining) environment output
                        _ -> Left "Runtime error: stack underflow during binary operation"
                PrintValue ->
                    case stack of
                        value:remaining -> run (pc + 1) remaining environment (value : output)
                        [] -> Left "Runtime error: stack underflow during print"
                Jump offset -> run (pc + 1 + offset) stack environment output
                JumpIfFalse offset ->
                    case stack of
                        VBool False:remaining -> run (pc + 1 + offset) remaining environment output
                        VBool True:remaining -> run (pc + 1) remaining environment output
                        VInt _: _ -> Left "Runtime error: expected a Boolean condition"
                        [] -> Left "Runtime error: stack underflow during conditional jump"

    update :: String -> Value -> Environment -> Environment
    update name value = map replace
      where
        replace (existing, oldValue)
            | existing == name = (existing, value)
            | otherwise = (existing, oldValue)

applyUnary :: UnaryOp -> Value -> Either String Value
applyUnary Negate (VInt value) = Right (VInt (negate value))
applyUnary Not (VBool value) = Right (VBool (not value))
applyUnary operator _ = Left ("Runtime error: invalid operand for " ++ show operator)

applyBinary :: BinOp -> Value -> Value -> Either String Value
applyBinary Equal left right = Right (VBool (left == right))
applyBinary NotEqual left right = Right (VBool (left /= right))
applyBinary Add (VInt left) (VInt right) = Right (VInt (left + right))
applyBinary Subtract (VInt left) (VInt right) = Right (VInt (left - right))
applyBinary Multiply (VInt left) (VInt right) = Right (VInt (left * right))
applyBinary Divide (VInt _) (VInt 0) = Left "Runtime error: division by zero"
applyBinary Divide (VInt left) (VInt right) = Right (VInt (left `quot` right))
applyBinary Less (VInt left) (VInt right) = Right (VBool (left < right))
applyBinary LessEqual (VInt left) (VInt right) = Right (VBool (left <= right))
applyBinary Greater (VInt left) (VInt right) = Right (VBool (left > right))
applyBinary GreaterEqual (VInt left) (VInt right) = Right (VBool (left >= right))
applyBinary And (VBool left) (VBool right) = Right (VBool (left && right))
applyBinary Or (VBool left) (VBool right) = Right (VBool (left || right))
applyBinary operator _ _ = Left ("Runtime error: invalid operands for " ++ show operator)
