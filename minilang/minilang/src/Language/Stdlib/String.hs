module Language.Stdlib.String
    ( stringLength      -- strlen
    ) where

import Language.Stdlib.String.Strlen (strlen)

stringLength :: String -> IO Integer
stringLength text = strlen text

buildString :: String -> String
buildString = id
