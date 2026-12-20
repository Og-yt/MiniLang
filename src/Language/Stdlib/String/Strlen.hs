{-# LANGUAGE BangPatterns #-}

module Language.Stdlib.String.Strlen (strlen, strlenUtf8) where

import Data.Char (ord)
import Data.List (foldl')

strlen :: String -> IO Integer
strlen = pure . strlenUtf8

-- Count UTF-8 bytes up to the first NUL, as in C's strlen.
strlenUtf8 :: String -> Integer
strlenUtf8 = foldl' countBytes 0 . takeWhile (/= '\0')
    where
        countBytes !count char
            | code <= 0x7f = count + 1
            | code <= 0x7ff = count + 2
            | code <= 0xffff = count + 3
            | otherwise = count + 4
            where code = ord char
