module Main (main) where

import Control.Monad (unless)
import qualified Data.Text as T
import Language.Minilang (Value(..), runSource)
import Language.Stdlib.String.Strcmp (strcmp, strcmpUtf8)
import System.Exit (exitFailure)

main :: IO ()
main = do
    checkStringCompare
    expect "arithmetic and precedence"
        "print(2 + 3 * 4);"
        (Right [VInt 14])
    expect "int declaration"
        "int number = 7; print(number);"
        (Right [VInt 7])
    expect "int declaration in for loop"
        "for (int i = 0; i < 3; i = i + 1) { print(i); } print(i);"
        (Right [VInt 0, VInt 1, VInt 2, VInt 3])
    expect "loop and assignment"
        "let total = 1; let n = 5; while (n > 1) { total = total * n; n = n - 1; } print(total);"
        (Right [VInt 120])
    expect "loop with initially false condition"
        "while (false) { print(1); } print(2);"
        (Right [VInt 2])
    expect "nested loops"
        "let i = 0; let j = 0; while (i < 2) { j = 0; while (j < 2) { print(i * 2 + j); j = j + 1; } i = i + 1; }"
        (Right [VInt 0, VInt 1, VInt 2, VInt 3])
    expect "loop branches and backward jumps"
        "let i = 0; let sum = 0; while (i < 1000) { if (i < 500) { sum = sum + i; } else { sum = sum + 1; } i = i + 1; } print(sum);"
        (Right [VInt 125250])
    expect "declaration repeated in a loop"
        "let i = 0; while (i < 2) { let x = i; i = i + 1; }"
        (Left "Runtime error: variable 'x' is already declared")
    expect "unexecuted declaration does not define a variable"
        "if (false) { let x = 1; } print(x);"
        (Left "Runtime error: undefined variable 'x'")
    expect "undefined names in unexecuted branches"
        "if (false) { print(missing); } else { print(7); }"
        (Right [VInt 7])
    expect "declaration in executed branch remains visible"
        "if (true) { let x = 1; } x = false; print(x);"
        (Right [VBool False])
    expect "declaration initializer is evaluated before duplicate check"
        "let x = 1; let x = missing;"
        (Left "Runtime error: undefined variable 'missing'")
    expect "assignment expression is evaluated before target check"
        "missing = 1 / 0;"
        (Left "Runtime error: division by zero")
    expect "loop with non-boolean condition"
        "while (1) { print(1); }"
        (Left "Runtime error: expected a Boolean condition")
    expect "while with missing opening parenthesis"
        "while true) { print(1); }"
        (Left "Syntax error: invalid while statement")
    expect "while with invalid condition"
        "while (1 + ) { print(1); }"
        (Left "Syntax error: invalid while statement")
    expect "while with missing closing parenthesis"
        "while (true { print(1); }"
        (Left "Syntax error: invalid while statement")
    expect "while with missing opening brace"
        "while (true) print(1);"
        (Left "Syntax error: invalid while statement")
    expect "while with missing closing brace"
        "while (true) { print(1);"
        (Left "Syntax error: invalid while statement")
    expect "malformed while nested in a for and if"
        "for (let i = 0; i < 1; i = i + 1) { if (true) { while (false { print(1); } } }"
        (Left "Syntax error: invalid while statement")
    expect "malformed while in else block"
        "if (false) { print(1); } else { while () { print(2); } }"
        (Left "Syntax error: invalid while statement")
    expect "malformed nested while"
        "while (true) { while (false) { print(1); } while true) {} }"
        (Left "Syntax error: invalid while statement")
    expect "other syntax errors inside while remain generic"
        "while (true) { print(1) }"
        (Left "Syntax error: could not parse the program")
    expect "non-while syntax errors remain generic"
        "if (true) { print(1) }"
        (Left "Syntax error: could not parse the program")
    expect "malformed assignment to while remains generic"
        "while = ;"
        (Left "Syntax error: could not parse the program")
    expect "for loop initialization, body and update"
        "for (let i = 0; i < 3; i = i + 1) { print(i); } print(i);"
        (Right [VInt 0, VInt 1, VInt 2, VInt 3])
    expect "for loop with initially false condition"
        "for (let i = 3; i < 3; i = i + 1) { print(99); } print(i);"
        (Right [VInt 3])
    expect "while loop inside for"
        "let i = 0; for (let j = 0; j < 2; j = j + 1) { i = 0; while (i < 2) { print(j * 2 + i); i = i + 1; } }"
        (Right [VInt 0, VInt 1, VInt 2, VInt 3])
    expect "for loop with non-boolean condition"
        "for (let i = 0; i; i = i + 1) { print(i); }"
        (Left "Runtime error: expected a Boolean condition")
    expect "for loop with invalid update"
        "for (let i = 0; i < 1; missing = i + 1) { print(i); }"
        (Left "Runtime error: assignment to undefined variable 'missing'")
    expect "for loop skips invalid body when condition is false"
        "for (let i = 0; i < 0; i = i + 1) { missing = 1; } print(i);"
        (Right [VInt 0])
    expect "for loop with malformed header"
        "for (let i = 0; i < 3; i = i + 1;) { print(i); }"
        (Left "Syntax error: could not parse the program")
    expect "conditional and booleans"
        "if (3 < 4 && !false) { print(true); } else { print(false); }"
        (Right [VBool True])
    expect "else branch"
        "if (1 == 2) { print(0); } else { print(42); }"
        (Right [VInt 42])
    expect "division by zero"
        "print(1 / 0);"
        (Left "Runtime error: division by zero")
    expect "strlen with a string literal"
        "import \"String\"; print(strlen(\"hello\")); print(strlen(\"\"));"
        (Right [VInt 5, VInt 0])
    expect "strlen with a variable and Unicode"
        "import \"String\"; string text = \"a\x3042\x1f600\"; print(strlen(text)); text = \"ok\"; print(strlen(text) + 1);"
        (Right [VInt 8, VInt 3])
    expect "string escapes and embedded NUL"
        "import \"String\"; let text = \"a\\\"b\\0ignored\"; print(text); print(strlen(text));"
        (Right [VString "a\"b\0ignored", VInt 3])
    expect "strlen requires String import"
        "print(strlen(\"hello\"));"
        (Left "Compile error: String requires import \"String\"")
    expect "nested string use requires String import"
        "import \"Array\"; Array<int> a = [strlen(\"x\")];"
        (Left "Compile error: String requires import \"String\"")
    expect "strlen argument type"
        "import \"String\"; print(strlen(1));"
        (Left "Runtime error: strlen expects a string")
    expect "strcmp compares strings"
        "import \"String\"; print(strcmp(\"abc\", \"abc\")); print(strcmp(\"abc\", \"abd\")); print(strcmp(\"abd\", \"abc\")); print(strcmp(\"a\", \"ab\"));"
        (Right [VInt 0, VInt (-1), VInt 1, VInt (-1)])
    expect "strcmp stops at NUL and compares UTF-8 strings"
        "import \"String\"; print(strcmp(\"a\\0z\", \"a\\0b\")); print(strcmp(\"あ\", \"い\"));"
        (Right [VInt 0, VInt (-1)])
    expect "strcmp requires String import"
        "print(strcmp(\"a\", \"b\"));"
        (Left "Compile error: String requires import \"String\"")
    expect "strcmp argument types"
        "import \"String\"; print(strcmp(\"a\", 1));"
        (Left "Runtime error: strcmp expects two strings")
    expect "strrchr finds the last matching character"
        "import \"String\"; print(strrchr(\"banana\", 97)); print(strrchr(\"あいあ\", 12354));"
        (Right [VInt 5, VInt 6])
    expect "strrchr returns the terminating NUL position"
        "import \"String\"; print(strrchr(\"a\\0ignored\", 0));"
        (Right [VInt 1])
    expect "strrchr returns -1 when the character is absent"
        "import \"String\"; print(strrchr(\"banana\", 120));"
        (Right [VInt (-1)])
    expect "strrchr requires String import"
        "print(strrchr(\"banana\", 97));"
        (Left "Compile error: String requires import \"String\"")
    expect "strrchr argument types"
        "import \"String\"; print(strrchr(1, 97));"
        (Left "Runtime error: strrchr expects a string and an integer")
    expect "strrchr rejects a non-integer code point"
        "import \"String\"; print(strrchr(\"banana\", true));"
        (Left "Runtime error: strrchr expects a string and an integer")
    expect "strrchr rejects invalid Unicode code points"
        "import \"String\"; print(strrchr(\"banana\", 1114112));"
        (Left "Runtime error: strrchr expects a valid Unicode code point")
    expect "strcat returns concatenated strings"
        "import \"String\"; let a = \"Hello \"; let b = \"World\"; print(7); print(strcat(a, b)); print(strcat(strcat(\"\", \"x\"), \"y\"));"
        (Right [VInt 7, VString "Hello World", VString "xy"])
    expect "strcat preserves embedded NUL"
        "import \"String\"; print(strcat(\"a\\0b\", \"c\"));"
        (Right [VString "a\0bc"])
    expect "strcat with non-string left argument"
        "import \"String\"; print(strcat(1, \"x\"));"
        (Left "Runtime error: strcat expects two strings")
    expect "strcat with non-string right argument"
        "import \"String\"; print(strcat(\"x\", true));"
        (Left "Runtime error: strcat expects two strings")
    expect "string concatenation"
        "import \"String\"; print(\"Hello \" \"World\");"
        (Right [VString "Hello World"])
    expect "array access inside strlen requires Array import"
        "import \"String\"; print(strlen(a[0]));"
        (Left "Compile error: Array requires import \"Array\"")
    expect "string condition is invalid"
        "import \"String\"; if (\"x\") { print(1); }"
        (Left "Runtime error: expected a Boolean condition")
    expect "invalid string escape"
        "import \"String\"; print(strlen(\"bad\\q\"));"
        (Left "Syntax error: could not parse the program")
    expect "malformed while after import"
        "import \"String\"; while (true { print(1); }"
        (Left "Syntax error: invalid while statement")
    expect "import Array without semicolon"
        "import \"Array\"\nArray<int> arr = [5,3,1,2,4]; print(arr[1]);"
        (Right [VInt 3])
    expect "repeated Array import"
        "import \"Array\"; import \"Array\"; Array<int> arr = []; print(len(arr));"
        (Right [VInt 0])
    expect "unknown import"
        "import \"Missing\"; print(1);"
        (Left "Compile error: unknown module 'Missing'")
    expect "array declaration without import"
        "Array<int> a = [1];"
        (Left "Compile error: Array requires import \"Array\"")
    expect "array use nested in a branch without import"
        "if (false) { print(len(1)); }"
        (Left "Compile error: Array requires import \"Array\"")
    expect "array index without import"
        "let a = 1; print(a[0]);"
        (Left "Compile error: Array requires import \"Array\"")
    expect "array assignment without import"
        "let a = 1; a[0] = 2;"
        (Left "Compile error: Array requires import \"Array\"")
    expect "import after statement"
        "print(1); import \"Array\";"
        (Left "Syntax error: could not parse the program")
    expect "invalid import"
        "import \"Array; print(1);"
        (Left "Syntax error: could not parse the program")
    expect "malformed while after import"
        "import \"Array\"; while (true { print(1); }"
        (Left "Syntax error: invalid while statement")
    expect "array declaration, index and len"
        "import \"Array\"; Array<int> arr = [5,3,1,2,4]; print(arr[0]); print(arr[4]); print(len(arr));"
        (Right [VInt 5, VInt 4, VInt 5])
    expect "array index and for traversal"
        "import \"Array\"; Array<int> arr = [5,3,1,2,4]; print(arr[1]); for (int i = 0; i < len(arr); i = i + 1) { print(arr[i]); }"
        (Right [VInt 3, VInt 5, VInt 3, VInt 1, VInt 2, VInt 4])
    expect "array traversal in while loop"
        "import \"Array\"; Array<int> arr = [5,3,1,2,4]; int i = 0; while (i < len(arr)) { print(arr[i]); i = i + 1; }"
        (Right [VInt 5, VInt 3, VInt 1, VInt 2, VInt 4])
    expect "array print"
        "import \"Array\"; Array<int> arr = [5, 3, 1]; print(arr);"
        (Right [VArray [5, 3, 1]])
    expect "array element assignment"
        "import \"Array\"; Array<int> arr = [1, 2, 3]; arr[1] = arr[0] + 10; print(arr);"
        (Right [VArray [1, 11, 3]])
    expect "array sum in loop"
        "import \"Array\"; Array<int> a = [5,3,1,2,4]; int s = 0; for (int i = 0; i < len(a); i = i + 1) { s = s + a[i]; } print(s);"
        (Right [VInt 15])
    expect "empty array"
        "import \"Array\"; Array<int> a = []; print(len(a));"
        (Right [VInt 0])
    expect "array index out of range"
        "import \"Array\"; Array<int> a = [1]; print(a[1]);"
        (Left "Runtime error: array index 1 is out of range (length 1)")
    expect "negative array index"
        "import \"Array\"; Array<int> a = [1]; print(a[-1]);"
        (Left "Runtime error: array index -1 is out of range (length 1)")
    expect "non-integer array index"
        "import \"Array\"; Array<int> a = [1]; print(a[true]);"
        (Left "Runtime error: array index must be an integer")
    expect "array elements must be integers"
        "import \"Array\"; Array<int> a = [1, true];"
        (Left "Runtime error: Array<int> elements must be integers")

expect :: String -> String -> Either String [Value] -> IO ()
expect label source expected =
    case runSource source of
        actual | actual == expected -> putStrLn ("PASS: " ++ label)
        actual -> do
            putStrLn ("FAIL: " ++ label ++ "\n  expected: " ++ show expected ++ "\n  got:      " ++ show actual)
            exitFailure

checkStringCompare :: IO ()
checkStringCompare = do
    actual <- strcmp (T.pack "a\0ignored") (T.pack "a\0different")
    unless (actual == EQ && strcmpUtf8 "あ" "い" == LT) $ do
        putStrLn ("FAIL: Haskell strcmp helpers returned " ++ show actual)
        exitFailure
