module Main (main) where

import Control.Monad (unless)
import Language.Minilang (Value(..), runSource)
import System.Exit (exitFailure)

main :: IO ()
main = do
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
    expect "loop with non-boolean condition"
        "while (1) { print(1); }"
        (Left "Runtime error: expected a Boolean condition")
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

expect :: String -> String -> Either String [Value] -> IO ()
expect label source expected =
    case runSource source of
        actual | actual == expected -> putStrLn ("PASS: " ++ label)
        actual -> do
            putStrLn ("FAIL: " ++ label ++ "\n  expected: " ++ show expected ++ "\n  got:      " ++ show actual)
            exitFailure
