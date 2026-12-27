#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
   EJOSHUA_MSG GJoshua::RegisterConsoleCommand(const GString& in_Command,
                                              const GString& in_SyntaxIS,
                                              const GString& in_SyntaxHelpMessage,
                                              CALLBACK_HANDLER_GS_crGS_cvrGS in_HandlingFunction,
                                              void* in_HandlingInstance)
   {
      GConsoleCommandStruct l_Command;
      l_Command.Command = in_Command;
      l_Command.Command.ToLower();
      if(!m_ConsoleCommandCalls.insert(l_Command.Command).second)
         return JOSHUA_ALREADY_INITIALIZED;

      l_Command.HandlingFunction = in_HandlingFunction;
      l_Command.HandlingInstance = in_HandlingInstance;
      l_Command.SyntaxIS = in_SyntaxIS;
      l_Command.SyntaxHelpMessage = in_SyntaxHelpMessage;
      m_ConsoleCommandHandlers.insert(hash_map<GString, GConsoleCommandStruct>::value_type(l_Command.Command, l_Command));
      return JOSHUA_OK;
   }

   bool GJoshua::ExecuteConsoleCommand(const GString& in_Command)
   {
      Log(in_Command);

      GString l_sCommand;
      vector<GString> l_Arguments;
      GString l_sArgument;
      bool l_bDoubleQuote = false;
      bool l_bSingleQuote = false;
      bool l_bClosedQuote = false;
      bool l_bSyntaxError = false;
      for(size_t i = 0; i < in_Command.size(); ++i)
      {
         if(l_bSyntaxError)
            break;

         const wchar_t l_Character[] = { in_Command[i], 0 };
         switch(l_Character[0])
         {
            case L'"':
               l_bSyntaxError = l_bClosedQuote;
               if(!l_bSingleQuote)
               {
                  l_bClosedQuote = l_bDoubleQuote;
                  l_bDoubleQuote = !l_bDoubleQuote;
               }
               break;

            case L'\'':
               l_bSyntaxError = l_bClosedQuote;
               if(!l_bDoubleQuote)
               {
                  l_bClosedQuote = l_bSingleQuote;
                  l_bSingleQuote = !l_bSingleQuote;
               }
               break;

            case L' ': case L'\t':
               if(!l_bSingleQuote && !l_bDoubleQuote)
               {
                  l_bClosedQuote = false;
                  l_Arguments.push_back(l_sArgument);
                  l_sArgument.clear();
                  break;
               }

            default:
               l_bSyntaxError = l_bClosedQuote;
               l_sArgument += l_Character;
               break;
         }
      }
      if(!l_sArgument.empty())
      {
         l_Arguments.push_back(l_sArgument);
         l_sArgument.clear();
      }
      if(l_bSyntaxError || !l_Arguments.size())
      {
         Log(L"Syntax Error, please review your entry");
         return false;
      }
      if(l_bSingleQuote || l_bDoubleQuote)
      {
         Log(L"Syntax Error, unterminated quoted string; please review your entry");
         return false;
      }

      l_sCommand = l_Arguments.front();
      l_Arguments.erase(l_Arguments.begin());
      l_sCommand.ToLower();
      const set<GString>::iterator l_Found = m_ConsoleCommandCalls.find(l_sCommand);
      if(l_Found == m_ConsoleCommandCalls.end())
      {
         Log(L"Unknown command, please review your entry");
         return false;
      }

      GConsoleCommandStruct& l_Command = m_ConsoleCommandHandlers[l_sCommand];
      if(l_Arguments.size() != l_Command.SyntaxIS.size())
      {
         Log(L"Syntax Error, expecting " + GString((UINT32)l_Command.SyntaxIS.size()) + L" parameters");
         Log(L"Usage: " + l_Command.SyntaxHelpMessage);
         return false;
      }

      GString l_sSyntax = l_Command.SyntaxIS;
      for(size_t i = 0; i < l_Arguments.size(); ++i)
      {
         wchar_t* l_pEnd;
         const wint_t l_iType = towupper(l_sSyntax[i]);
         const wchar_t* l_pParameter = l_Arguments[i].c_str();
         switch(l_iType)
         {
            case L'I':
               wcstol(l_pParameter, &l_pEnd, 10);
               if(l_pEnd != l_pParameter + l_Arguments[i].size())
               {
                  Log(L"Syntax Error, expecting integer parameter");
                  Log(L"Usage: " + l_Command.SyntaxHelpMessage);
                  return false;
               }
               break;

            case L'F':
               wcstod(l_pParameter, &l_pEnd);
               if(l_pEnd != l_pParameter + l_Arguments[i].size())
               {
                  Log(L"Syntax Error, expecting floating-point parameter");
                  Log(L"Usage: " + l_Command.SyntaxHelpMessage);
                  return false;
               }
               break;

            case L'N':
               if(!IsIP(l_Arguments[i].c_str()))
               {
                  Log(L"Syntax Error, expecting IP");
                  Log(L"Usage: " + l_Command.SyntaxHelpMessage);
                  return false;
               }
            case L'P':
            {
               const size_t l_iColon = l_Arguments[i].find(L':');
               GString l_sPort;
               if(l_iColon != GString::npos)
               {
                  l_sPort = l_Arguments[i].substr(l_iColon + 1);
                  wcstol(l_sPort.c_str(), &l_pEnd, 10);
                  if(l_pEnd != l_sPort.c_str() + l_sPort.size())
                  {
                     Log(L"Syntax Error, port is invalid");
                     Log(L"Usage: " + l_Command.SyntaxHelpMessage);
                     return false;
                  }
                  l_Arguments[i] = l_Arguments[i].substr(0, l_iColon);
               }
               else
                  l_sPort = L"0";

               l_Arguments.insert(l_Arguments.begin() + i + 1, l_sPort);
               l_sSyntax.insert(l_sSyntax.begin() + i + 1, L'I');
               if(!IsIP(l_Arguments[i].c_str()))
               {
                  Log(L"Syntax Error, expecting IP");
                  Log(L"Usage: " + l_Command.SyntaxHelpMessage);
                  return false;
               }
               ++i;
               break;
            }
         }
      }

      const GString l_sResult(static_cast<const GString&>(
         CALL_HANDLER(l_Command.HandlingInstance, l_Command.HandlingFunction)(l_sCommand, l_Arguments)));
      if(!l_sResult.empty())
         Log(l_sCommand + ":: " + l_sResult);
      return true;
   }

   GString GJoshua::ConsoleSystemCommandsHandler(const GString& in_Command, const vector<GString>& in_Arguments)
   {
      if(in_Command == GString(L"ping"))
      {
         if(m_pClient)
         {
            const INT16 l_iPing = m_iPing;
            return GString("Ping: ") + GString(l_iPing);
         }
         return L"Can't ping server from server";
      }
      if(in_Command == GString(L"say"))
      {
         GGameEventSPtr l_Event = CREATE_GAME_EVENT(Event::GChatEvent);
         Event::GGameEvent* l_pEvent = l_Event.get();
         if(!l_pEvent)
            return L"Impossible to broadcast, Events System is not yet initialized";
         if(m_pClient)
            l_pEvent->m_iSource = m_pClient->Id();
         else
            l_pEvent->m_iSource = 0;
         l_Event->m_iTarget = Event::ESpecialTargets::BroadcastHumanPlayers;
         static_cast<Event::GChatEvent*>(l_pEvent)->Message(in_Arguments.front());
         RaiseEvent(l_Event);
         return L"Message broadcasted";
      }
      if(in_Command == GString(L"help"))
      {
         Log(L"Available Commands:");
         size_t l_iWidth = 0;
         for(set<GString>::const_iterator i = m_ConsoleCommandCalls.begin(); i != m_ConsoleCommandCalls.end(); ++i)
         {
            if(i->size() > l_iWidth)
               l_iWidth = i->size();
         }
         wchar_t* l_pLabel = new wchar_t[l_iWidth + 1];
         for(set<GString>::const_iterator i = m_ConsoleCommandCalls.begin(); i != m_ConsoleCommandCalls.end(); i++)
         {
            wcscpy(l_pLabel, i->c_str());
            wcscat(l_pLabel, L":");
            wmemset(l_pLabel + i->size() + 1, L' ', l_iWidth - i->size());
            l_pLabel[l_iWidth + 1] = 0;
            Log(L"  " + GString(l_pLabel) + L"  " + m_ConsoleCommandHandlers[*i].SyntaxHelpMessage);
         }
         return GString();
      }
      if(in_Command == GString(L"crashexit"))
      {
         Log(L"Quitting");
         g_Joshua.Quit();
         exit(0);
      }
      if(in_Command == GString(L"clock"))
         return "Clock is : " + GString(m_fClock);
      if(in_Command == GString(L"time"))
         return "Game time is : " + GString(m_fGameTime);
      if(in_Command == GString(L"set_time"))
      {
         Log("Game time set to: " + in_Arguments.front());
         GameTime(in_Arguments.front().ToREAL64());
         return GString();
      }
      if(in_Command == GString(L"speed"))
         return "Game speed is : " + GString(m_fGameSpeed);
      if(in_Command == GString(L"set_speed"))
      {
         Log("Game speed set to: " + in_Arguments.front());
         GameSpeed(in_Arguments.front().ToREAL64());
         return GString();
      }
      if(in_Command == GString(L"set_aggr"))
      {
         Log("AI aggressiveness: " + in_Arguments.front());
         in_Arguments.front().ToREAL32();
         return GString();
      }
      if(in_Command == GString(L"priority"))
      {
         if(in_Arguments.front() == GString("normal"))
         {
            if(SetProcessPriorityNormal())
               return L"  Change successful.";
         }
         else if(in_Arguments.front() == GString("low"))
         {
            if(SetProcessPriorityLow())
               return L"  Change successful.";
         }
         else if(in_Arguments.front() == GString("high"))
         {
            if(SetProcessPriorityHigh())
               return L"  Change successful.";
         }
         return L" Priority change failed";
      }
      if(in_Command == "debug")
      {
         DebugBreak();
         return "OK";
      }
      return "?? Unknown Command ??";
   }
}
