{-# LANGUAGE OverloadedStrings #-}

module Language.Stdlib.String.Strrev (strrev) where

import Data.List (reverse)

strrev :: String -> String
strrev = reverse

