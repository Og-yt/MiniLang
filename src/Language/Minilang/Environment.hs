module Language.Minilang.Environment
    ( Environment
    , newEnvironment
    , loadVariable
    , storeVariable
    ) where

import Control.Monad.ST (ST)
import Data.Array.ST (STArray, newArray, readArray, writeArray)
import Language.Minilang.Types (Value(..), VarIndex)

type Environment s = STArray s VarIndex (Maybe Value)

newEnvironment :: Int -> ST s (Environment s)
newEnvironment size =
    newArray (0, size - 1) Nothing

loadVariable :: Environment s -> VarIndex -> ST s (Maybe Value)
loadVariable env index =
    readArray env index

storeVariable :: Environment s -> VarIndex -> Value -> ST s ()
storeVariable env index value = case value of
    VInt n -> n `seq` writeArray env index (Just value)
    VBool b -> b `seq` writeArray env index (Just value)
    VArray items -> sum items `seq` writeArray env index (Just value)
    VString text -> text `seq` writeArray env index (Just value)