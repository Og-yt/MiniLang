module Language.Stdlib.String.Strrchr (strrchr) where

import Data.List (findIndex)
import Language.Stdlib.String.Strlen (strlenUtf8)

strrchr :: String -> Char -> Maybe Int
strrchr source character
    | character == '\0' = Just (fromInteger (strlenUtf8 text))
    | otherwise = do
        reverseIndex <- findIndex (== character) (reverse text)
        let characterIndex = length text - reverseIndex - 1
        pure (fromInteger (strlenUtf8 (take characterIndex text)))
    where
        text = takeWhile (/= '\0') source