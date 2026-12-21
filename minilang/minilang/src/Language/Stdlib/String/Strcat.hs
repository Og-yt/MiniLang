{-# LANGUAGE OverloadedStrings #-}

module Language.Stdlib.String.Strcat where

import Language.Minilang.Types

strcat :: Expr -> Expr -> Expr
strcat left right = StringConcat left right