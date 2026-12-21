module Main (main) where

import Language.Minilang (Value(..), runSource)
import System.Environment (getArgs)
import System.Exit (exitFailure)

main :: IO ()
main = do
    arguments <- getArgs
    source <- case arguments of
        [] -> getContents
        [path] -> readFile path
        _ -> do
            putStrLn "Usage: minilang [source-file]"
            exitFailure
    case runSource source of
        Left err -> putStrLn err >> exitFailure
        Right values -> mapM_ printValue values

printValue :: Value -> IO ()
printValue (VInt value) = print value
printValue (VBool value) = print value
printValue (VArray items) = print items
printValue (VString text) = putStrLn text
