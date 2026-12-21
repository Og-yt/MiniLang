module Language.Minilang
    ( Value(..)
    , runSource
    ) where

import Control.Monad.ST (ST, runST)
import Data.Array (array, listArray, (!))
import Data.Char (isAlpha, isAlphaNum, isDigit)
import qualified Data.Map.Strict as Map
import Language.Control.While (compileWhile, whileStatement)
import Language.Control.For (compileFor, forStatement)
import Language.Minilang.Environment
    ( Environment, loadVariable, newEnvironment, storeVariable )
import Language.Minilang.Error (whileSyntaxError)
import Language.Minilang.Import (validateImport, statementUsesArray, statementUsesString)
import Language.Stdlib.Array (arrayIndex, arrayLength, arrayUpdate, buildArray)
import Language.Stdlib.String.Strcmp (strcmpUtf8)
import Language.Stdlib.String.Strlen (strlenUtf8)
import Language.Stdlib.String.Strrchr (strrchr)
import Language.Stdlib.String.Strrev (strrev)
import Language.Minilang.Types
    ( Stack
    , Code
    , Program
    , SymbolTable
    , VarIndex
    , Instruction
        ( JumpIfFalse
        , Halt
        , PushInt
        , PushBool
        , PushString
        , Load
        , DeclareVar
        , Store
        , ApplyUnary
        , ApplyBinary
        , PrintValue
        , BuildArray
        , IndexArray
        , StoreIndex
        , ArrayLen
        , StrLen
        , StrCmp
        , StrCat
        , Strrchr
        , StrRev
        , Jump
        )
    , Stmt(..)
    , BinOp(..)
    , UnaryOp(..)
    , Expr(..)
    , Value(..) 
    )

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
    , sepBy
    , skipSpaces
    , string
    , (<++)
    )

runSource :: String -> Either String [Value]
runSource source = do
    (imports, statements) <- parseProgram source
    mapM_ validateImport imports
    if "Array" `notElem` imports && any statementUsesArray statements
        then Left "Compile error: Array requires import \"Array\""
        else pure ()

    if "String" `notElem` imports && any statementUsesString statements
        then Left "Compile error: String requires import \"String\""
        else pure ()
    let symbols = makeSymbolTable statements
    code <- compileProgram symbols statements
    execute symbols code

isUnicodeScalar :: Integer -> Bool
isUnicodeScalar codepoint =
    codepoint >= 0
        && codepoint <= 0x10ffff
        && not (codepoint >= 0xd800 && codepoint <= 0xdfff)

parseProgram :: String -> Either String ([String], Program)
parseProgram source =
    case [program | (program, "") <- readP_to_S programParser source] of
        [] -> case whileSyntaxError keyword symbol declaration identifier expression statement block diagnosticSource of
            Just err -> Left err
            Nothing -> Left "Syntax error: could not parse the program"
        programs -> Right (last programs)
    where
        programParser = do
            skipSpaces
            imports <- many importDeclaration
            statements <- many statement
            eof
            pure (imports, statements)
        diagnosticSource =
            case readP_to_S (skipSpaces *> many importDeclaration) source of
                [] -> source
                results -> snd (last results)

importDeclaration :: ReadP String
importDeclaration = do
    _ <- keyword "import"
    _ <- string "\""
    name <- munch1 (\c -> c /= '"' && c /= '\n' && c /= '\r')
    _ <- string "\""
    skipSpaces
    _ <- (symbol ";" >> pure ()) <++ pure ()
    pure name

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
    <++ whileStatement keyword symbol expression block
    <++ forStatement keyword symbol declaration identifier expression block
    <++ arrayAssignment
    <++ assignment

declaration :: ReadP Stmt
declaration =
    (do
        _ <- keyword "let"
        name <- identifier
        _ <- symbol "="
        value <- expression
        _ <- symbol ";"
        pure (Declare name value))
    <++ intDeclaration
    <++ stringDeclaration
    <++ arrayDeclaration

-- Array<int> arr = [5, 3, 1, 2, 4];
arrayDeclaration :: ReadP Stmt
arrayDeclaration = do
    _ <- keyword "Array"
    _ <- symbol "<"
    _ <- (keyword "int" <++ keyword "double" <++ keyword "string")
    _ <- symbol ">"
    name <- identifier
    _ <- symbol "="
    elements <- between (symbol "[") (symbol "]") (expression `sepBy` symbol ",")
    _ <- symbol ";"
    pure (ArrayDeclare name elements)

-- arr[0] = 5;
arrayAssignment :: ReadP Stmt
arrayAssignment = do
    name <- identifier
    position <- between (symbol "[") (symbol "]") expression
    _ <- symbol "="
    value <- expression
    _ <- symbol ";"
    pure (ArrayAssign name position value)

intDeclaration :: ReadP Stmt
intDeclaration = do
    _ <- keyword "int"
    name <- identifier
    _ <- symbol "="
    value <- expression
    _ <- symbol ";"
    pure (Declare name value)

stringDeclaration :: ReadP Stmt
stringDeclaration = do
    _ <- keyword "string"
    name <- identifier
    _ <- symbol "="
    value <- expression
    _ <- symbol ";"
    pure (Declare name value)

doubleDeclaration :: ReadP Stmt
doubleDeclaration = do
    _ <- keyword "double"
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
    <++ (StringLiteral <$> stringLiteral)
    <++ (Length <$> (keyword "len" *> between (symbol "(") (symbol ")") expression))
    <++ (StringLength <$> (keyword "strlen" *> between (symbol "(") (symbol ")") expression))
    <++ (uncurry StringCompare
        <$> (keyword "strcmp" *> between (symbol "(") (symbol ")") stringCompareArguments))
    <++ (uncurry StringConcat
        <$> (keyword "strcat" *> between (symbol "(") (symbol ")") stringConcatArguments))
    <++ stringReverseCharacter
    <++ indexOrVariable
    <++ between (symbol "(") (symbol ")") expression

stringCompareArguments :: ReadP (Expr, Expr)
stringCompareArguments = do
    left <- expression
    _ <- symbol ","
    right <- expression
    pure (left, right)

stringConcatArguments :: ReadP (Expr, Expr)
stringConcatArguments = do
    left <- expression
    _ <- symbol ","
    right <- expression
    pure (left, right)

stringReverseCharacter :: ReadP Expr
stringReverseCharacter = do
    _ <- keyword "strrchr"
    _ <- symbol "("
    string <- expression
    _ <- symbol ","
    character <- expression
    _ <- symbol ")"
    pure (StringReverseCharacter string character)

stringReverse :: ReadP Expr
stringReverse = do
    _ <- keyword "strrev"
    _ <- symbol "("
    string <- expression
    _ <- symbol ")"
    pure (StringReverse string)

stringLiteral :: ReadP String
stringLiteral = do
    _ <- string "\""
    contents <- many stringCharacter
    _ <- string "\""
    skipSpaces
    pure contents
    where
        stringCharacter =
            (string "\\" *> escapedCharacter)
            <++ satisfy (\c -> c /= '"' && c /= '\\' && c /= '\n' && c /= '\r')
        escapedCharacter =
            ('"' <$ string "\"")
            <++ ('\\' <$ string "\\")
            <++ ('\n' <$ string "n")
            <++ ('\r' <$ string "r")
            <++ ('\t' <$ string "t")
            <++ ('\0' <$ string "0")

indexOrVariable :: ReadP Expr
indexOrVariable = do
    name <- identifier
    (Index (Variable name) <$> between (symbol "[") (symbol "]") expression)
        <++ pure (Variable name)

makeSymbolTable :: Program -> SymbolTable
makeSymbolTable statements = Map.fromList (zip uniqueNames [0..])
    where
        uniqueNames = Map.keys (Map.fromList [(name, ()) | name <- concatMap statementNames statements])

        statementNames (Declare name value) = name : expressionNames value
        statementNames (Assign name value) = name : expressionNames value
        statementNames (Print value) = expressionNames value
        statementNames (ArrayDeclare name values) = name : concatMap expressionNames values
        statementNames (ArrayAssign name position value) =
            name : expressionNames position ++ expressionNames value
        statementNames (If condition yes no) =
            expressionNames condition ++ concatMap statementNames (yes ++ no)
        statementNames (While condition body) =
            expressionNames condition ++ concatMap statementNames body
        statementNames (For initial condition update body) =
            statementNames initial ++ expressionNames condition
                ++ statementNames update ++ concatMap statementNames body

        expressionNames (IntLiteral _) = []
        expressionNames (BoolLiteral _) = []
        expressionNames (StringLiteral _) = []
        expressionNames (Variable name) = [name]
        expressionNames (Index array position) = expressionNames array ++ expressionNames position
        expressionNames (Length array) = expressionNames array
        expressionNames (StringLength value) = expressionNames value
        expressionNames (StringCompare left right) =
            expressionNames left ++ expressionNames right
        expressionNames (StringConcat left right) =
            expressionNames left ++ expressionNames right
        expressionNames (StringReverseCharacter value character) =
            expressionNames value ++ expressionNames character
        expressionNames (StringReverse value) = expressionNames value
        expressionNames (Unary _ value) = expressionNames value
        expressionNames (Binary _ left right) = expressionNames left ++ expressionNames right

resolveVariable :: SymbolTable -> String -> Either String VarIndex
resolveVariable symbols name =
    case Map.lookup name symbols of
        Just index -> Right index
        Nothing -> Left ("Compile error: missing variable '" ++ name ++ "' in symbol table")

compileProgram :: SymbolTable -> Program -> Either String Code
compileProgram symbols statements = do
    body <- compileBlock symbols statements
    pure (body ++ [Halt])

compileBlock :: SymbolTable -> [Stmt] -> Either String Code
compileBlock symbols statements = concat <$> mapM (compileStatement symbols) statements

compileStatement :: SymbolTable -> Stmt -> Either String Code
compileStatement symbols (Declare name value) = do
    index <- resolveVariable symbols name
    compiled <- compileExpression symbols value
    pure (compiled ++ [DeclareVar index])
compileStatement symbols (Assign name value) = do
    index <- resolveVariable symbols name
    compiled <- compileExpression symbols value
    pure (compiled ++ [Store index])
compileStatement symbols (Print value) = do
    compiled <- compileExpression symbols value
    pure (compiled ++ [PrintValue])
compileStatement symbols (ArrayDeclare name values) = do
    index <- resolveVariable symbols name
    compiled <- mapM (compileExpression symbols) values
    pure (concat compiled ++ [BuildArray (length values), DeclareVar index])
compileStatement symbols (ArrayAssign name position value) = do
    index <- resolveVariable symbols name
    positionCode <- compileExpression symbols position
    valueCode <- compileExpression symbols value
    pure (positionCode ++ valueCode ++ [StoreIndex index])
compileStatement symbols (If condition yes no) = do
    conditionCode <- compileExpression symbols condition
    yesCode <- compileBlock symbols yes
    noCode <- compileBlock symbols no
    pure (conditionCode
        ++ [JumpIfFalse (length yesCode + 1)]
        ++ yesCode
        ++ [Jump (length noCode)]
        ++ noCode)
compileStatement symbols (While condition body) =
    compileWhile (compileExpression symbols) (compileBlock symbols) condition body
compileStatement symbols (For initial condition update body) =
    compileFor (compileExpression symbols) (compileBlock symbols) initial condition update body

compileExpression :: SymbolTable -> Expr -> Either String Code
compileExpression _ (IntLiteral value) = Right [PushInt value]
compileExpression _ (BoolLiteral value) = Right [PushBool value]
compileExpression _ (StringLiteral value) = Right [PushString value]
compileExpression symbols (Variable name) = do
    index <- resolveVariable symbols name
    pure [Load index]
compileExpression symbols (Index array position) = do
    arrayCode <- compileExpression symbols array
    positionCode <- compileExpression symbols position
    pure (arrayCode ++ positionCode ++ [IndexArray])
compileExpression symbols (Length array) = do
    compiled <- compileExpression symbols array
    pure (compiled ++ [ArrayLen])
compileExpression symbols (StringLength value) = do
    compiled <- compileExpression symbols value
    pure (compiled ++ [StrLen])
compileExpression symbols (StringCompare left right) = do
    leftCode <- compileExpression symbols left
    rightCode <- compileExpression symbols right
    pure (leftCode ++ rightCode ++ [StrCmp])
compileExpression symbols (StringConcat left right) = do
    leftCode <- compileExpression symbols left
    rightCode <- compileExpression symbols right
    pure (leftCode ++ rightCode ++ [StrCat])
compileExpression symbols (StringReverseCharacter value character) = do
    valueCode <- compileExpression symbols value
    characterCode <- compileExpression symbols character
    pure (valueCode ++ characterCode ++ [Strrchr])
compileExpression symbols (StringReverse value) = do
    compiled <- compileExpression symbols value
    pure (compiled ++ [StrRev])
compileExpression symbols (Unary operator value) = do
    compiled <- compileExpression symbols value
    pure (compiled ++ [ApplyUnary operator])
compileExpression symbols (Binary operator left right) = do
    leftCode <- compileExpression symbols left
    rightCode <- compileExpression symbols right
    pure (leftCode ++ rightCode ++ [ApplyBinary operator])

execute :: SymbolTable -> Code -> Either String [Value]
execute symbols code = runST $ do
    environment <- newEnvironment (Map.size symbols)
    run 0 [] environment []
    where
        codeLength = length code
        instructions = listArray (0, codeLength - 1) code
        names = array (0, Map.size symbols - 1) [(index, name) | (name, index) <- Map.toList symbols]

        run :: Int -> Stack -> Environment s -> [Value] -> ST s (Either String [Value])
        run pc stack environment output
            | pc < 0 || pc >= codeLength = pure (Left "Runtime error: program counter out of bounds")
            | otherwise =
                case instructions ! pc of
                    Halt -> pure (Right (reverse output))
                    PushInt value -> run (pc + 1) (VInt value : stack) environment output
                    PushBool value -> run (pc + 1) (VBool value : stack) environment output
                    PushString value -> run (pc + 1) (VString value : stack) environment output
                    Load index -> do
                        existing <- loadVariable environment index
                        case existing of
                            Nothing -> pure (Left ("Runtime error: undefined variable '" ++ names ! index ++ "'"))
                            Just value -> run (pc + 1) (value : stack) environment output
                    DeclareVar index ->
                        case stack of
                            value:remaining -> do
                                existing <- loadVariable environment index
                                case existing of
                                    Just _ -> pure (Left ("Runtime error: variable '" ++ names ! index ++ "' is already declared"))
                                    Nothing -> do
                                        storeVariable environment index value
                                        run (pc + 1) remaining environment output
                            [] -> pure (Left "Runtime error: stack underflow during declaration")
                    Store index ->
                        case stack of
                            value:remaining -> do
                                existing <- loadVariable environment index
                                case existing of
                                    Just _ -> do
                                        storeVariable environment index value
                                        run (pc + 1) remaining environment output
                                    Nothing -> pure (Left ("Runtime error: assignment to undefined variable '" ++ names ! index ++ "'"))
                            [] -> pure (Left "Runtime error: stack underflow during assignment")
                    ApplyUnary operator ->
                        case stack of
                            value:remaining ->
                                case applyUnary operator value of
                                    Left err -> pure (Left err)
                                    Right result -> run (pc + 1) (result : remaining) environment output
                            [] -> pure (Left "Runtime error: stack underflow during unary operation")
                    ApplyBinary operator ->
                        case stack of
                            right:left:remaining ->
                                case applyBinary operator left right of
                                    Left err -> pure (Left err)
                                    Right result -> run (pc + 1) (result : remaining) environment output
                            _ -> pure (Left "Runtime error: stack underflow during binary operation")
                    PrintValue ->
                        case stack of
                            value:remaining -> run (pc + 1) remaining environment (value : output)
                            [] -> pure (Left "Runtime error: stack underflow during print")
                    BuildArray count ->
                        let (elements, remaining) = splitAt count stack
                        in if length elements < count
                            then pure (Left "Runtime error: stack underflow during array construction")
                            else case buildArray (reverse elements) of
                                Left err -> pure (Left err)
                                Right array -> run (pc + 1) (array : remaining) environment output
                    IndexArray ->
                        case stack of
                            position:array:remaining ->
                                case arrayIndex array position of
                                    Left err -> pure (Left err)
                                    Right result -> run (pc + 1) (result : remaining) environment output
                            _ -> pure (Left "Runtime error: stack underflow during array access")
                    ArrayLen ->
                        case stack of
                            array:remaining ->
                                case arrayLength array of
                                    Left err -> pure (Left err)
                                    Right result -> run (pc + 1) (result : remaining) environment output
                            [] -> pure (Left "Runtime error: stack underflow during len")
                    StrLen ->
                        case stack of
                            VString text:remaining ->
                                run (pc + 1) (VInt (strlenUtf8 text) : remaining) environment output
                            _: _ -> pure (Left "Runtime error: strlen expects a string")
                            [] -> pure (Left "Runtime error: stack underflow during strlen")
                    StrCmp ->
                        case stack of
                            right:left:remaining ->
                                case (left, right) of
                                    (VString leftText, VString rightText) ->
                                        let result = case strcmpUtf8 leftText rightText of
                                                LT -> -1
                                                EQ -> 0
                                                GT -> 1
                                        in run (pc + 1) (VInt result : remaining) environment output
                                    _ -> pure (Left "Runtime error: strcmp expects two strings")
                            _ -> pure (Left "Runtime error: stack underflow during strcmp")
                    StrCat ->
                        case stack of
                            right:left:remaining ->
                                case (left, right) of
                                    (VString leftText, VString rightText) ->
                                        run (pc + 1) (VString (leftText ++ rightText) : remaining) environment output
                                    _ -> pure (Left "Runtime error: strcat expects two strings")
                            _ -> pure (Left "Runtime error: stack underflow during strcat")
                    Strrchr ->
                        case stack of
                            character:string:remaining ->
                                case (character, string) of
                                    (VInt codepoint, VString str)
                                        | isUnicodeScalar codepoint ->
                                            case strrchr str (toEnum (fromInteger codepoint)) of
                                                Nothing -> run (pc + 1) (VInt (-1) : remaining) environment output
                                                Just index ->
                                                    run (pc + 1) (VInt (fromIntegral index) : remaining) environment output
                                        | otherwise ->
                                            pure (Left "Runtime error: strrchr expects a valid Unicode code point")
                                    _ -> pure (Left "Runtime error: strrchr expects a string and an integer")
                            _ -> pure (Left "Runtime error: stack underflow during strrchr")
                    StrRev ->
                        case stack of
                            VString str:remaining ->
                                run (pc + 1) (VString (strrev str) : remaining) environment output
                            _ -> pure (Left "Runtime error: strrev expects a string")
                    StoreIndex index ->
                        case stack of
                            value:position:remaining -> do
                                existing <- loadVariable environment index
                                case existing of
                                    Nothing -> pure (Left ("Runtime error: assignment to undefined variable '" ++ names ! index ++ "'"))
                                    Just array ->
                                        case arrayUpdate array position value of
                                            Left err -> pure (Left err)
                                            Right updated -> do
                                                storeVariable environment index updated
                                                run (pc + 1) remaining environment output
                            _ -> pure (Left "Runtime error: stack underflow during array assignment")
                    Jump offset -> run (pc + 1 + offset) stack environment output
                    JumpIfFalse offset ->
                        case stack of
                            VBool False:remaining -> run (pc + 1 + offset) remaining environment output
                            VBool True:remaining -> run (pc + 1) remaining environment output
                            VInt _: _ -> pure (Left "Runtime error: expected a Boolean condition")
                            VArray _: _ -> pure (Left "Runtime error: expected a Boolean condition")
                            VString _: _ -> pure (Left "Runtime error: expected a Boolean condition")
                            [] -> pure (Left "Runtime error: stack underflow during conditional jump")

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
