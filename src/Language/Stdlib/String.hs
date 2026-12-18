{-# LANGUAGE ForeignFunctionInterface #-}

import Foreign.C.String (CString, withCString)
import Foreign.C.Types  (CSize)

module Language.Stdlib.String
    ( stringLength      -- strlen
    , stringConcat      -- strcat
    , stringSubstring   -- substr
    , stringIndex       -- strindex
    , stringReplace     -- strreplace
    , stringContains    -- strstr
    , stringStartsWith  -- strncmp
    , stringCompare     -- strcmp
    ) where

module Language.Stdlib.String (stringLength) where

import Language.Stdlib.String.Strlen (strlen)

foreign import ccall unsafe "__strlen"
    c_strlen :: CString -> IO CSize

stringLength :: String -> IO Integer
stringLength text = strlen text

import Data.List (isPrefixOf, isInfixOf, isSuffixOf, findIndex)

buildString :: String -> String
buildString = id
