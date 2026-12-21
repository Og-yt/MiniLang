module Language.Stdlib.Array
    ( buildArray
    , arrayIndex
    , arrayUpdate
    , arrayLength
    ) where

import Language.Minilang.Types (Value(..))

buildArray :: [Value] -> Either String Value
buildArray values = VArray <$> mapM element values
    where
        element (VInt number) = Right number
        -- element (VString string) = Right string
        element _ = Left "Runtime error: Array<int> elements must be integers"

arrayIndex :: Value -> Value -> Either String Value
arrayIndex (VArray items) (VInt position)
    | inBounds position items = Right (VInt (items !! fromInteger position))
    | otherwise = Left (outOfRange position items)
arrayIndex (VArray _) _ = Left "Runtime error: array index must be an integer"
arrayIndex _ _ = Left "Runtime error: only arrays can be indexed"

arrayUpdate :: Value -> Value -> Value -> Either String Value
arrayUpdate (VArray items) (VInt position) (VInt number)
    | inBounds position items =
        let (before, rest) = splitAt (fromInteger position) items
        in Right (VArray (before ++ number : drop 1 rest))
    | otherwise = Left (outOfRange position items)
arrayUpdate (VArray _) (VInt _) _ = Left "Runtime error: Array<int> elements must be integers"
arrayUpdate (VArray _) _ _ = Left "Runtime error: array index must be an integer"
arrayUpdate _ _ _ = Left "Runtime error: only arrays can be indexed"

arrayLength :: Value -> Either String Value
arrayLength (VArray items) = Right (VInt (toInteger (length items)))
arrayLength _ = Left "Runtime error: len expects an array"

inBounds :: Integer -> [a] -> Bool
inBounds position items = position >= 0 && position < toInteger (length items)

outOfRange :: Integer -> [a] -> String
outOfRange position items =
    "Runtime error: array index " ++ show position
        ++ " is out of range (length " ++ show (length items) ++ ")"
