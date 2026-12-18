module Main (main) where

import Control.Monad (unless)
import Foreign.C.String (withCStringLen)
import Language.Stdlib.String.Strlen (strlen)
import System.Exit (exitFailure)

main :: IO ()
main = do
    check "" 0
    check "hello" 5
    check "a\0b" 1
    expected <- withCStringLen "\x3042" (pure . toInteger . snd)
    check "\x3042" expected

check :: String -> Integer -> IO ()
check text expected = do
    actual <- strlen text
    unless (actual == expected) $ do
        putStrLn ("Expected " ++ show expected ++ ", got " ++ show actual)
        exitFailure
