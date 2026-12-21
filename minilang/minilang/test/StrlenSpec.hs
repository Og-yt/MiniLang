module Main (main) where

import Control.Monad (unless)
import Language.Stdlib.String (stringLength)
import System.Exit (exitFailure)

main :: IO ()
main = do
    check "" 0
    check "hello" 5
    check "a\0b" 1
    check "\xa2" 2
    check "\x3042" 3
    check "\x1f600" 4

check :: String -> Integer -> IO ()
check text expected = do
    actual <- stringLength text
    unless (actual == expected) $ do
        putStrLn ("Expected " ++ show expected ++ ", got " ++ show actual)
        exitFailure
