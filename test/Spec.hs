module Main (main) where

import Control.Monad (unless)
import Language.Minilang (Value(..), runSource)
import System.Exit (exitFailure)

main :: IO ()
main = do
    expect "arithmetic and precedence"
        "print(2 + 3 * 4);"
        (Right [VInt 14])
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
