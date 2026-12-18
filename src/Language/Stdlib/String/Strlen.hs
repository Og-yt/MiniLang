{-# LANGUAGE BangPatterns #-}

module Language.Stdlib.String.Strlen (strlen) where

import Foreign.C.String (withCString)
import Foreign.Ptr (plusPtr)
import Foreign.Storable (peek)

-- Count encoded bytes up to the first NUL, as in C's strlen.
strlen :: String -> IO Integer
strlen text = withCString text (go 0)
    where
        go !count ptr = do
            byte <- peek ptr
            if byte == 0
                then pure count
                else go (count + 1) (ptr `plusPtr` 1)
