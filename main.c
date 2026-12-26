/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Non-Blocking UART Finite State Machine Engine (STM32L4)
  * @author         : Rhett House
  ******************************************************************************
  * @description
  * Interrupt-driven serial terminal state machine running on an STM32
  * NUCLEO-L476RG (ARM Cortex-M4) over USART2 (115200 baud, 8N1). Combines
  * C application state logic with external ARM assembly routines for
  * pointer-based variable manipulation.
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include <stdlib.h>

/* Private variables ---------------------------------------------------------*/
UART_HandleTypeDef huart2;
DMA_HandleTypeDef hdma_usart2_rx;
DMA_HandleTypeDef hdma_usart2_tx;

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_DMA_Init(void);

/* External ARM Cortex-M4 Assembly Routines */
extern void var_increase(uint8_t *var);
extern void var_decrease(uint8_t *var);

/* UART Interrupt Synchronization Flags & Buffer */
volatile uint8_t dataAvail = 0;
char rx_buff[1];

/* Terminal UI & State Strings */
uint8_t Welcome[] = "\r\n"
		"ooooo   ooooo   .oooooo.   oooooo   oooooo     oooo oooooooooo.   oooooo   oooo                   \r\n"
		"888'   `888'  d8P'  `Y8b   `888.    `888.     .8'  `888'   `Y8b   `888.   .8'                   \r\n"
		" 888     888  888      888   `888.   .8888.   .8'    888      888   `888. .8'                     \r\n"
		" 888ooooo888  888      888    `888  .8'`888. .8'     888      888    `888.8'                      \r\n"
		" 888     888  888      888     `888.8'  `888.8'      888      888     `888'                       \r\n"
		" 888     888  `88b    d88'      `888'    `888'       888     d88'      888                         \r\n"
		"o888o   o888o  `Y8bood8P'        `8'      `8'       o888bood8P'       o888o                         \r\n"
		"\r\n"
		" ooooooo.         .o.        oooooooo.   ooooooooooooo ooooo      ooo  ooooooooooo  ooooooooo   \r\n"
		" 88   `Y88.      .888.      `888   `Y88. 8'   888   `8 `888b.     `8' `888'     `8 `888   `Y88 \r\n"
		" 88   .d88'     .8 888.      888   .d88'      888       8 `88b.    8   888          888   .d88  \r\n"
		" 88ooo88P'     .8' `888.     888ooo88P'       888       8   `88b.  8   888oooo8     888ooo88P'   \r\n"
		" 88           .88ooo8888.    888`88b.         888       8     `88b.8   888          888`88b.    \r\n"
		" 88          .8'     `888.   888  `88b.       888       8       `888   888       o  888  `88b. \r\n"
		" 88o        o88o     o8888o o888o  o888o     o888o     o8o        `8  o888ooooood8 o888o  o888 \r\n"
		"\r\n"
		"Welcome to the town of Snake Bed! The year is 1873. Bandits have been terrorizing this\r\n"
		"town for too long. Some of the townsfolk have decided to track down the bandits themselves.\r\n"
		"Follow the clues and stop the bandits before you become their latest victim!\r\n"
		"Press (p) to play, or (x) to exit.\r\n";

uint8_t Goodbye[] = "See you later! You can restart the game by pressing the reset button.\r\n";
uint8_t charactor_sel[] = "Select your character! Descriptions (d), Prospector (p), Sheriff (s), Miss Priss (m), or Coach Driver (c)\r\n";
uint8_t difficulty_sel[] = "Select difficulty! Easy (e) or Hard (h)\r\n";
uint8_t charactor_desc[] = "\r\nProspector: carries one stick of dynamite.\r\nSheriff: has two deputies.\r\nMiss Priss: can charm two people.\r\nCoachman: gets extra time.\r\n";
uint8_t town_description[] = "\r\nThe town of Snake Bed lies before you. Where would you like to go?\r\nSaloon (s)\r\nBank (b)\r\nSheriff's Office (o)\r\nGeneral Store (g)\r\nCoach Depot (c)\r\nLook at map (m)\r\n\r\n";

/* HUD & Inventory Strings */
uint8_t inv_charm[] = "charm=";
uint8_t inv_dynamite[] = "dynamite=";
uint8_t inv_deputy[] = "deputies=";
uint8_t inv_time[] = "time elapsed=";
uint8_t inv_time_allow[] = "time when ambushes start=";

uint8_t inv_disp_0[] = "0";
uint8_t inv_disp_1[] = "1";
uint8_t inv_disp_2[] = "2";
uint8_t inv_disp_3[] = "3";
uint8_t inv_disp_4[] = "4";
uint8_t inv_disp_5[] = "5";
uint8_t inv_disp_6[] = "6";
uint8_t inv_disp_7[] = "7";
uint8_t inv_disp_8[] = "8";
uint8_t inv_disp_9[] = "9";

/* Dynamic ASCII Town Map */
uint8_t town_map1[] = "@ = player location\r\n"
		"   /========\\        /-----------\\      \r\n"
		"  /  SALOON  \\       | [:]  STORE|     \r\n"
		" /------------\\      |           |     \r\n"
		" | [::]  [::] |      |    |[]|   |      \r\n"
		" |------------|      +----|  |---+      \r\n"
		" |   ||][||   |                         \r\n"
		"--------------------------------------\r\n";
uint8_t location_s[] = "       @                              \r\n                                     \r\n";
uint8_t location_g[] = "                           @        \r\n                                     \r\n";
uint8_t location_b[] = "                                    \r\n  @                                  \r\n";
uint8_t location_d[] = "                                    \r\n                   @                 \r\n";
uint8_t location_o[] = "                                    \r\n                               @    \r\n";
uint8_t town_map2[] =
		"--------------------------------------\r\n"
		"                         .----------.\r\n"
		"  .---------.    ####    | SHERIFF  |\r\n"
		"  | $ BANK$ |   #    #   | [*] [##] |\r\n"
		"  |=========|  #      #  |____||____|\r\n"
		"  | |  _  | | #********#             \r\n"
		"  | | | | | |  * -- ..*              \r\n"
		"  |_|_|_|_|_|  * || ..*              \r\n"
		"               *------*              \r\n"
		"                depot                \r\n\r\n";

/* Saloon Text */
uint8_t saloon_intro[] = "Smoke and piano music fill the air of the Leaky Spittoon Saloon.\r\n"
		"Being the middle of a Tuesday, the only people here are the barkeep, the piano player, and a group of regulars playing poker.\r\n"
		"What would you like to do?\r\n"
		"Talk to Barry the barkeep (b), talk to Piano Pete (p), join the card game (c), or exit (x)\r\n";
uint8_t piano_riddle[] = "\r\n=== PIANO PETE ===\r\n"
		"Piano Pete scratches his head over the upright piano keys:\r\n"
		"\"One of the outlaws was humming their secret password\r\n"
		"tune last night! I remember which notes was sharp.\r\n"
		"He plays F#, C#, G#, and D#\r\n"
		"but I cain't remember what that there key is named. I always remember my tunes by key!\r\n"
		"Which major key uses them there 4 sharps?\"\r\n"
		"Enter a single lowercase letter (a-g): \r\n";
uint8_t piano_riddle_done[] = "\r\nThis one's done did!\r\n\r\n";
uint8_t barkeep_talk[] = "\r\nYou find out a lot of local gossip, but nothing about the bandits. (time +1) Press (c) to continue\r\n";
uint8_t poker_game_words[] = "\r\nSo you decided to play poker with the guys\r\n"
		"that are playing at 2pm on a Tuesday. See, they's what ya call 'professionals.'\r\n"
		"You lose a lot of money and time. (time +2) Press (c) to continue\r\n";
uint8_t ask_charm[] = "\r\nUse charm? (y) for yes, otherwise enter puzzle answer.\r\n";
uint8_t piano_riddle_charm[] = "\r\nYou charm Piano Pete into playing 'Oh! Susanna.' (Clue found!)\r\n";
uint8_t piano_riddle_dynamite[] = "\r\nYou light a fuse by the piano bench and Pete yells 'Oh! Susanna! Key of E!'\r\n"
		"You throw the dynamite through the open window into the well out back. BOOM!\r\n"
		"And that's how the first swimmin' pool in the west got made. (Clue +1)\r\n";
uint8_t piano_riddle_success[] = "\r\nThat's right, key of E o' course! Oh! Susanna, he was a-hummin' Oh! Susanna! (Clue found!)\r\n\r\n";
uint8_t piano_riddle_fail[] = "\r\nWrong key! Pete shakes his head and keeps playing. (time +1)\r\n";

/* Bank Text */
uint8_t bank_intro[] = "\r\nThere are three people in the bank: a customer (c), the manager (m), and the teller (t), or exit (x).\r\nWho do you want to talk to?\r\n";
uint8_t bank_customer[] = "\r\nThe customer, Joe Toofy, won't stop talking about his sheep herd. Waste of time. (time +1) Press (c) to continue\r\n";
uint8_t bank_manager[] = "\r\nThe bank manager is now also a guard after the old guard was shot in the bandits' last robbery.\r\n"
		"His story is heartwrenching, but useless. (time +1) Press (c) to continue\r\n";
uint8_t bank_puzzle[] = "The teller squints at a rain-smudged serial log:\r\n"
		"\"Three of the stolen notes had end digits that add up to 13.\r\n"
		"The bandits dropped notes #914 and #672 on the wet floor,\r\n"
		"but got away with note #53_ (last digit smudged by rain).\r\n"
		"What is the missing last digit of the stolen note?\"\r\n"
		"Enter a single digit (0-9): \r\n";
uint8_t bank_puzzle_success[] = "\r\nThe answer's 7. What could it mean? (Clue +1)\r\n";
uint8_t bank_puzzle_fail[] = "\r\nNever did have to worry about excess education. (time +1)\r\n";
uint8_t bank_puzzle_over[] = "\r\nThis puzzle's done been solved, let's look somewhere else.\r\n";
uint8_t bank_puzzle_charm[] = "\r\nYou apply your charms to the teller. He suddenly remembers the missing digit: #537! (Clue +1)\r\n";
uint8_t bank_puzzle_dynamite[] = "\r\nYou light the stick of dynamite. The teller yells: \"It's 7! Note #537!\"\r\n"
		"You throw the dynamite out the window at the apple tree out back. BOOM! (Clue +1)\r\n";

/* Sheriff's Office Text */
uint8_t sheriff_intro[] = "\r\nThere's a deputy, a prisoner, and a note on the desk.\r\n"
		"What do you investigate? Prisoner (p), Deputy (d), Note (n), Exit (x)\r\n";
uint8_t deputy_dialogue[] = "\r\nDeputy ain't much help. (time +1) Press (c) to continue\r\n";
uint8_t note_puzzle_text[] = "\r\n=== U.S. MARSHAL'S ENCRYPTED DISPATCH ===\r\n"
		"You find a coded telegraph from the U.S. Marshal:\r\n"
		"\"RECRUITER wears a E-R-Z-O-H-U hat.\r\n"
		"Hum the secret tune at the time on the stolen bill at the meeting place to the hat man.\"\r\n"
		"At the bottom is a cipher grid stamped 'BADGE SHIFT +3':\r\n"
		"  Plain:  A B C D E F G H I J K L M N O P Q R S T U V W X Y Z\r\n"
		"  Cipher: D E F G H I J K L M N O P Q R S T U V W X Y Z A B C\r\n"
		"Shift each letter BACK by 3 to decode E-R-Z-O-H-U.\r\n"
		"Enter the first decoded letter (a-z): \r\n";
uint8_t note_puzzle_charm[] = "\r\nWith a sudden flash of 'inspiration' the deputy says 'b-o-w-l-e-r'. (Clue +1)\r\n";
uint8_t note_puzzle_dynamite[] = "\r\nYou read the note aloud while lighting the dynamite. The prisoner and deputy yell 'BOWLER!' in unison.\r\n"
		"You throw the dynamite out the window at the gallows out back. BOOM! (Clue +1)\r\n";
uint8_t note_puzzle_success[] = "\r\n'b-o-w-l-e-r' — the recruiter wears a bowler hat! (Clue +1)\r\n";
uint8_t note_puzzle_fail[] = "\r\nGibberish! Try again. (time +1)\r\n";
uint8_t note_puzzle_over[] = "\r\nThis one's done did! Let's look somewhere else.\r\n";
uint8_t prisioner_dialogue[] = "\r\nJust keeps saying: 'I didn't do nothin'. I didn't see nothin'. I ain't sayin' nothin'.' (time +1) Press (c) to continue\r\n";

/* Coach Depot & General Store Text */
uint8_t depot_intro[] = "\r\nA young ranch hand is tending to a horse in the depot; on the wall is a map of the town.\r\n"
		"What do you do? Talk to stable boy (s), examine the horse (h), look at map (m), or exit (x)\r\n";
uint8_t look_a_horse[] = "\r\nYep. That's a horse alright. (time +1) Press (c) to continue\r\n";
uint8_t stable_boy_convo[] = "\r\nThe boy won't stop jabbering about some book he read about a girl chasing a rabbit down a hole. (time +1) Press (c) to continue\r\n";
uint8_t map_puzzle[] =
		"\r\n          === SNAKE BED TOWN STREET MAP ===\r\n"
		" [SALOON]      [NORTH PLAZA]      [GENERAL STORE]\r\n"
		" [ALLEY]       [MAIN STREET]      [WATER TOWER]\r\n"
		" [BANK]        [COACH DEPOT]      [SHERIFF]\r\n"
		" [SOUTH FORD]  [CANYON TRAIL]     [OUTPOST]\r\n\r\n"
		"The stable boy points to the depot map:\r\n"
		"\"The gang left the Bank heading North past the Alley after the robbery, cut\r\n"
		"East past the Saloon through North Plaza, and stopped right\r\n"
		"before the road drops South toward the Water Tower!\"\r\n"
		"Follow the streets on the map—where did the wagon stop?\r\n"
		"Saloon (s), Sheriff (o), or General Store (g)?\r\n";
uint8_t map_puzzle_success[] = "\r\nThey stopped in front of the General Store! (Clue +1)\r\n";
uint8_t map_puzzle_fail[] = "\r\nWhat were they doing at the water tower?! (time +1)\r\n";
uint8_t map_puzzle_over[] = "\r\nThis clue's done been got. Better look somewheres else.\r\n";
uint8_t map_puzzle_charm[] = "\r\nYou charm the stable hand into telling you they stopped in front of the General Store. (Clue +1)\r\n";
uint8_t map_puzzle_dynamite[] = "\r\nSparks sizzle as you light the dynamite.\r\n"
		"The stable hand cries 'The store! They stopped in front of the General Store!'\r\n"
		"You throw the dynamite out the open window. BOOM! (Clue +1)\r\n";
uint8_t this_a_dead_End[] = "\r\nDarn that ol' store-keep! I ain't come here to buy nothin'! (time +1)\r\n";

/* Combat & Ending Text */
uint8_t shootout_intro[] = "\r\nLooks like the gang's been tracking you too! Get ready for a shootout!\r\n";
uint8_t ask_deputy[] = "\r\nYer deputy steps forward: 'Let me handle this!' Let him? (y) for yes.\r\n";
uint8_t draw[] = "\r\nPress (d) to draw and fire.\r\n";
uint8_t shootout_success[] = "\r\nYou got the varmint right between the eyes.\r\n";
uint8_t shootout_fail[] = "\r\nSo that's what being shot feels like. Game over.\r\n";
uint8_t one_less_deputy[] = "\r\nThe deputy sacrifices himself so you can escape!\r\n";
uint8_t ask_dynamite[] = "\r\nUse yer dynamite? (y) for yes.\r\n";
uint8_t go_boom[] = "\r\nYou light the fuse and they commence to runnin' away. BOOM! Missed, but he sure is runnin' fast now! (dynamite -1)\r\n";

uint8_t final_shootout_intro[] = "\r\nPutting the clues together, you find the recruiter outside the General Store.\r\n"
		"He leads you to the secret hideout! Time for the showdown with these no-good varmints!\r\n";
uint8_t final_shootout_success[] = "\r\nYou draw yer trusty Army Colt faster than greased lightnin'.\r\n"
		"The gang leader is dead before anyone else can even clear leather! The remaining bandits surrender.\r\n";
uint8_t final_shootout_fail[] = "\r\nYer just a bit too slow. Bullets swarm like angry hornets as the darkness takes you.\r\n";
uint8_t final_shootout_dynamite[] = "\r\nIt's truly amazing how fast a lit boom candle takes the fight out of a small cave full of bandits.\r\n"
		"After they toss down their weapons in surrender, you bite the fuse of the dynamite before it explodes.\r\n";
uint8_t final_shootout_deputy[] = "\r\nThe bandits yell 'Them tin stars won't save you!' and open fire.\r\n"
		"Ducking behind boulders, you and the deputy go to work. When the smoke clears, the remaining bandits surrender.\r\n";

uint8_t you_win_yay[] = "\r\n"
		"  .oo     oo.        _        oo          ooo             \r\n"
		"    oo  ` 80        .8 8.      088.       .888'            \r\n"
		"     oo  00       .0    0.     0000       00000            \r\n"
		"       00        00 '    8.     000       000 0              \r\n"
		"       00       .08       8.    000      000  00              \r\n"
		"       00   '   .800    ` 88.    000000000    00            \r\n"
		"     boodo        o00000o8        0000000     000            \r\n\r\n"
		" oooooo   oooooo     oooo    ooooo   ooooo      ooo             \r\n"
		" `888.    `888.     .8'      `888'   `888b.     `8' \r\n"
		"   `888.   .8888.   .8'       888     8 `88b.    8   \r\n"
		"    `888  .8'`888. .8'        888     8   `88b.  8        \r\n"
		"     `888.8'  `888.8'         888     8     `88b.8   \r\n"
		"      `888'    `888'          888     8       `888      \r\n"
		"       `8'      `8'          o888o   o8o        `8     \r\n"
		"Press RESET button on microcontroller to start a new game.\r\n";

uint8_t you_lose_good_daySir[] = "\r\n"
		"  .oooooo.          .o.       ooo        ooooo oooooooooooo\r\n"
		"  d8P'  `Y8b        .888.      `88.       .888' `888'      \r\n"
		" 888               .8 888.      888b     d'888   888         \r\n"
		" 888              .8' `888.     8 Y88. .P  888   888oooo8    \r\n"
		" 888     ooooo   .88ooo8888.    8  `888'   888   888          \r\n"
		" `88.    .88'   .8'     `888.   8    Y     888   888        \r\n"
		"  `Y8bood8P'   o88o     o8888o o8o        o888o o888ooooood8 \r\n\r\n"
		"   .oooooo.   oooooo     oooo oooooooooooo ooooooooo.        \r\n"
		"  d8P'  `Y8b   `888.     .8'  `888'     `8 `888   `Y88.      \r\n"
		" 888      888   `888.   .8'    888          888   .d88'      \r\n"
		" 888      888    `888. .8'     888oooo8     888ooo88P'       \r\n"
		" 888      888     `888.8'      888          888`88b.         \r\n"
		" `88b    d88'      `888'       888       o  888  `88b.       \r\n"
		"  `Y8bood8P'        `8'       o888ooooood8 o888o  o888o       \r\n"
		"Press RESET button on microcontroller to start a new game.\r\n";

/* State Machine Variables */
uint8_t time = 0;
uint8_t T = 0;
uint8_t clues = 0;
uint8_t clues_needed = 0;
uint8_t deputies = 0;
uint8_t charm = 0;
uint8_t dynamite = 0;
uint8_t char_selected = 0;
uint8_t location = 3;
uint8_t music_clue = 0;
uint8_t sheriff_clue = 0;
uint8_t depot_clue = 0;
uint8_t bank_clue = 0;
uint8_t store_clue = 0;
uint8_t win_chance = 50;
uint8_t map_clue = 0;

int main(void)
{
  HAL_Init();
  SystemClock_Config();

  MX_GPIO_Init();
  MX_USART2_UART_Init();
  MX_DMA_Init();

  /* Arm non-blocking 1-byte UART receive interrupt */
  HAL_UART_Receive_IT(&huart2, (uint8_t *)rx_buff, 1);

  typedef enum {
    town,
    bank,
    Sherriff_office,
    saloon,
    coach_depot,
    store,
    encounter,
    map,
    shootOut,
    finalShowdown,
    start_menue,
    char_sel_state,
    diff_sel_state,
    char_discription,
    music_game,
    barkeep,
    card_game,
    state_bank_customer,
    state_bank_manager,
    state_bank_puzzle,
    prisoner_talk,
    state_deputy_talk,
    state_note_puzzle,
    Look_at_horse_state,
    stable_boy,
    map_puzzle_state,
    GameOver,
    You_Win
  } GameState;

  GameState currentState = start_menue;
  uint8_t promptSent = 0;

  while (1) {
    switch (currentState) {

      case start_menue:
        if (!promptSent) {
          HAL_Delay(300);
          HAL_UART_Transmit(&huart2, Welcome, sizeof(Welcome) - 1, 200);
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 'p') {
            srand(HAL_GetTick());
            currentState = diff_sel_state;
            promptSent = 0;
          } else if (rx_buff[0] == 'x') {
            currentState = GameOver;
            promptSent = 0;
          }
        }
        break;

      case diff_sel_state:
        if (!promptSent) {
          HAL_UART_Transmit_IT(&huart2, difficulty_sel, sizeof(difficulty_sel));
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 'e') {
            T = 7;
            clues_needed = 3;
            win_chance = 75;
            currentState = char_sel_state;
            promptSent = 0;
          } else if (rx_buff[0] == 'h') {
            T = 5;
            clues_needed = 4;
            win_chance = 40;
            currentState = char_sel_state;
            promptSent = 0;
          }
        }
        break;

      case char_sel_state:
        if (!promptSent) {
          HAL_UART_Transmit_IT(&huart2, charactor_sel, sizeof(charactor_sel));
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 'd') {
            currentState = char_discription;
            promptSent = 0;
          } else if (rx_buff[0] == 'p') {
            dynamite = 1;
            char_selected = 2;
            currentState = town;
            promptSent = 0;
          } else if (rx_buff[0] == 'm') {
            charm = 2;
            char_selected = 1;
            currentState = town;
            promptSent = 0;
          } else if (rx_buff[0] == 's') {
            deputies = 2;
            char_selected = 3;
            currentState = town;
            promptSent = 0;
          } else if (rx_buff[0] == 'c') {
            var_increase(&T);
            var_increase(&T);
            char_selected = 4;
            currentState = town;
            promptSent = 0;
          }
        }
        break;

      case char_discription:
        HAL_UART_Transmit(&huart2, charactor_desc, sizeof(charactor_desc) - 1, 200);
        promptSent = 0;
        currentState = char_sel_state;
        break;

      case town:
        if (!promptSent) {
          HAL_UART_Transmit_IT(&huart2, town_description, sizeof(town_description));
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 's') {
            currentState = saloon;
            promptSent = 0;
          } else if (rx_buff[0] == 'b') {
            currentState = bank;
            promptSent = 0;
          } else if (rx_buff[0] == 'o') {
            currentState = Sherriff_office;
            promptSent = 0;
          } else if (rx_buff[0] == 'g') {
            currentState = store;
            promptSent = 0;
          } else if (rx_buff[0] == 'c') {
            currentState = coach_depot;
            promptSent = 0;
          } else if (rx_buff[0] == 'm') {
            currentState = map;
            promptSent = 0;
          }
        }
        break;

      /* Saloon & Sub-States */
      case saloon:
        location = 1;
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, saloon_intro, sizeof(saloon_intro) - 1, 300);
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 'b') {
            currentState = barkeep;
            promptSent = 0;
          } else if (rx_buff[0] == 'p') {
            currentState = music_game;
            promptSent = 0;
          } else if (rx_buff[0] == 'c') {
            currentState = card_game;
            promptSent = 0;
          } else if (rx_buff[0] == 'x') {
            currentState = encounter;
            promptSent = 0;
          }
        }
        break;

      case music_game:
        if (music_clue == 1) {
          HAL_UART_Transmit(&huart2, piano_riddle_done, sizeof(piano_riddle_done) - 1, 200);
          currentState = saloon;
          promptSent = 0;
          break;
        }
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, piano_riddle, sizeof(piano_riddle) - 1, 200);
          if (charm > 0) {
            HAL_UART_Transmit(&huart2, ask_charm, sizeof(ask_charm) - 1, 200);
          } else if (dynamite > 0) {
            HAL_UART_Transmit(&huart2, ask_dynamite, sizeof(ask_dynamite) - 1, 200);
          }
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (charm > 0 && rx_buff[0] == 'y') {
            var_decrease(&charm);
            var_increase(&music_clue);
            HAL_UART_Transmit(&huart2, piano_riddle_charm, sizeof(piano_riddle_charm) - 1, 200);
            currentState = saloon;
            promptSent = 0;
          } else if (dynamite > 0 && rx_buff[0] == 'y') {
            var_decrease(&dynamite);
            var_increase(&music_clue);
            HAL_UART_Transmit(&huart2, piano_riddle_dynamite, sizeof(piano_riddle_dynamite) - 1, 200);
            currentState = saloon;
            promptSent = 0;
          } else if (rx_buff[0] == 'e') {
            var_increase(&music_clue);
            HAL_UART_Transmit(&huart2, piano_riddle_success, sizeof(piano_riddle_success) - 1, 200);
            currentState = saloon;
            promptSent = 0;
          } else {
            var_increase(&time);
            HAL_UART_Transmit(&huart2, piano_riddle_fail, sizeof(piano_riddle_fail) - 1, 200);
            currentState = saloon;
            promptSent = 0;
          }
        }
        break;

      case barkeep:
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, barkeep_talk, sizeof(barkeep_talk) - 1, 200);
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 'c') {
            var_increase(&time);
            currentState = saloon;
            promptSent = 0;
          }
        }
        break;

      case card_game:
        if (!promptSent) {
          HAL_UART_Transmit_IT(&huart2, poker_game_words, sizeof(poker_game_words));
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 'c') {
            var_increase(&time);
            var_increase(&time);
            currentState = saloon;
            promptSent = 0;
          }
        }
        break;

      case encounter:
        clues = music_clue + sheriff_clue + map_clue + bank_clue;
        if (clues >= clues_needed) {
          currentState = finalShowdown;
          promptSent = 0;
          break;
        }
        if (time >= T) {
          currentState = shootOut;
          promptSent = 0;
          break;
        } else {
          currentState = town;
          promptSent = 0;
          break;
        }

      /* Bank & Sub-States */
      case bank:
        location = 5;
        if (!promptSent) {
          HAL_UART_Transmit_IT(&huart2, bank_intro, sizeof(bank_intro));
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 'c') {
            currentState = state_bank_customer;
            promptSent = 0;
          } else if (rx_buff[0] == 'm') {
            currentState = state_bank_manager;
            promptSent = 0;
          } else if (rx_buff[0] == 't') {
            currentState = state_bank_puzzle;
            promptSent = 0;
          } else if (rx_buff[0] == 'x') {
            currentState = encounter;
            promptSent = 0;
          }
        }
        break;

      case state_bank_customer:
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, bank_customer, sizeof(bank_customer) - 1, 200);
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 'c') {
            var_increase(&time);
            currentState = bank;
            promptSent = 0;
          }
        }
        break;

      case state_bank_manager:
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, bank_manager, sizeof(bank_manager) - 1, 200);
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 'c') {
            var_increase(&time);
            currentState = bank;
            promptSent = 0;
          }
        }
        break;

      case state_bank_puzzle:
        if (bank_clue == 1) {
          HAL_UART_Transmit(&huart2, bank_puzzle_over, sizeof(bank_puzzle_over) - 1, 200);
          currentState = bank;
          promptSent = 0;
          break;
        }
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, bank_puzzle, sizeof(bank_puzzle) - 1, 200);
          if (charm > 0) {
            HAL_UART_Transmit(&huart2, ask_charm, sizeof(ask_charm) - 1, 200);
          } else if (dynamite > 0) {
            HAL_UART_Transmit(&huart2, ask_dynamite, sizeof(ask_dynamite) - 1, 200);
          }
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (charm > 0 && rx_buff[0] == 'y') {
            var_decrease(&charm);
            var_increase(&bank_clue);
            HAL_UART_Transmit(&huart2, bank_puzzle_charm, sizeof(bank_puzzle_charm) - 1, 200);
            currentState = bank;
            promptSent = 0;
          } else if (dynamite > 0 && rx_buff[0] == 'y') {
            var_decrease(&dynamite);
            var_increase(&bank_clue);
            HAL_UART_Transmit(&huart2, bank_puzzle_dynamite, sizeof(bank_puzzle_dynamite) - 1, 200);
            currentState = bank;
            promptSent = 0;
          } else if (rx_buff[0] == '7') {
            var_increase(&bank_clue);
            HAL_UART_Transmit(&huart2, bank_puzzle_success, sizeof(bank_puzzle_success) - 1, 200);
            currentState = bank;
            promptSent = 0;
          } else {
            var_increase(&time);
            HAL_UART_Transmit(&huart2, bank_puzzle_fail, sizeof(bank_puzzle_fail) - 1, 200);
            currentState = bank;
            promptSent = 0;
          }
        }
        break;

      /* Sheriff's Office & Sub-States */
      case Sherriff_office:
        location = 3;
        if (!promptSent) {
          HAL_UART_Transmit_IT(&huart2, sheriff_intro, sizeof(sheriff_intro));
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 'p') {
            currentState = prisoner_talk;
            promptSent = 0;
          } else if (rx_buff[0] == 'd') {
            currentState = state_deputy_talk;
            promptSent = 0;
          } else if (rx_buff[0] == 'n') {
            currentState = state_note_puzzle;
            promptSent = 0;
          } else if (rx_buff[0] == 'x') {
            currentState = encounter;
            promptSent = 0;
          }
        }
        break;

      case prisoner_talk:
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, prisioner_dialogue, sizeof(prisioner_dialogue) - 1, 200);
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 'c') {
            var_increase(&time);
            currentState = Sherriff_office;
            promptSent = 0;
          }
        }
        break;

      case state_deputy_talk:
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, deputy_dialogue, sizeof(deputy_dialogue) - 1, 200);
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 'c') {
            var_increase(&time);
            currentState = Sherriff_office;
            promptSent = 0;
          }
        }
        break;

      case state_note_puzzle:
        if (sheriff_clue == 1) {
          HAL_UART_Transmit(&huart2, note_puzzle_over, sizeof(note_puzzle_over) - 1, 200);
          currentState = Sherriff_office;
          promptSent = 0;
          break;
        }
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, note_puzzle_text, sizeof(note_puzzle_text) - 1, 200);
          if (charm > 0) {
            HAL_UART_Transmit(&huart2, ask_charm, sizeof(ask_charm) - 1, 200);
          } else if (dynamite > 0) {
            HAL_UART_Transmit(&huart2, ask_dynamite, sizeof(ask_dynamite) - 1, 200);
          }
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (charm > 0 && rx_buff[0] == 'y') {
            var_decrease(&charm);
            var_increase(&sheriff_clue);
            HAL_UART_Transmit(&huart2, note_puzzle_charm, sizeof(note_puzzle_charm) - 1, 200);
            currentState = Sherriff_office;
            promptSent = 0;
          } else if (dynamite > 0 && rx_buff[0] == 'y') {
            var_decrease(&dynamite);
            var_increase(&sheriff_clue);
            HAL_UART_Transmit(&huart2, note_puzzle_dynamite, sizeof(note_puzzle_dynamite) - 1, 200);
            currentState = Sherriff_office;
            promptSent = 0;
          } else if (rx_buff[0] == 'b') {
            var_increase(&sheriff_clue);
            HAL_UART_Transmit(&huart2, note_puzzle_success, sizeof(note_puzzle_success) - 1, 200);
            currentState = Sherriff_office;
            promptSent = 0;
          } else {
            var_increase(&time);
            HAL_UART_Transmit(&huart2, note_puzzle_fail, sizeof(note_puzzle_fail) - 1, 200);
            currentState = Sherriff_office;
            promptSent = 0;
          }
        }
        break;

      /* General Store & Coach Depot */
      case store:
        location = 2;
        HAL_UART_Transmit(&huart2, this_a_dead_End, sizeof(this_a_dead_End) - 1, 200);
        var_increase(&time);
        currentState = town;
        promptSent = 0;
        break;

      case coach_depot:
        location = 4;
        if (!promptSent) {
          HAL_UART_Transmit_IT(&huart2, depot_intro, sizeof(depot_intro));
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 'h') {
            currentState = Look_at_horse_state;
            promptSent = 0;
          } else if (rx_buff[0] == 's') {
            currentState = stable_boy;
            promptSent = 0;
          } else if (rx_buff[0] == 'm') {
            currentState = map_puzzle_state;
            promptSent = 0;
          } else if (rx_buff[0] == 'x') {
            currentState = encounter;
            promptSent = 0;
          }
        }
        break;

      case Look_at_horse_state:
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, look_a_horse, sizeof(look_a_horse) - 1, 200);
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 'c') {
            var_increase(&time);
            currentState = coach_depot;
            promptSent = 0;
          }
        }
        break;

      case stable_boy:
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, stable_boy_convo, sizeof(stable_boy_convo) - 1, 200);
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (rx_buff[0] == 'c') {
            var_increase(&time);
            currentState = coach_depot;
            promptSent = 0;
          }
        }
        break;

      case map_puzzle_state:
        if (map_clue == 1) {
          HAL_UART_Transmit(&huart2, map_puzzle_over, sizeof(map_puzzle_over) - 1, 200);
          currentState = coach_depot;
          promptSent = 0;
          break;
        }
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, map_puzzle, sizeof(map_puzzle) - 1, 200);
          if (charm > 0) {
            HAL_UART_Transmit(&huart2, ask_charm, sizeof(ask_charm) - 1, 200);
          } else if (dynamite > 0) {
            HAL_UART_Transmit(&huart2, ask_dynamite, sizeof(ask_dynamite) - 1, 200);
          }
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (charm > 0 && rx_buff[0] == 'y') {
            var_decrease(&charm);
            var_increase(&map_clue);
            HAL_UART_Transmit(&huart2, map_puzzle_charm, sizeof(map_puzzle_charm) - 1, 200);
            currentState = coach_depot;
            promptSent = 0;
          } else if (dynamite > 0 && rx_buff[0] == 'y') {
            var_decrease(&dynamite);
            var_increase(&map_clue);
            HAL_UART_Transmit(&huart2, map_puzzle_dynamite, sizeof(map_puzzle_dynamite) - 1, 200);
            currentState = coach_depot;
            promptSent = 0;
          } else if (rx_buff[0] == 'g') {
            var_increase(&map_clue);
            HAL_UART_Transmit(&huart2, map_puzzle_success, sizeof(map_puzzle_success) - 1, 200);
            currentState = coach_depot;
            promptSent = 0;
          } else {
            var_increase(&time);
            HAL_UART_Transmit(&huart2, map_puzzle_fail, sizeof(map_puzzle_fail) - 1, 200);
            currentState = coach_depot;
            promptSent = 0;
          }
        }
        break;

      /* ASCII Map & HUD Renderer */
      case map:
        HAL_UART_Transmit(&huart2, town_map1, sizeof(town_map1) - 1, 200);
        if (location == 1) {
          HAL_UART_Transmit(&huart2, location_s, sizeof(location_s) - 1, 200);
        } else if (location == 2) {
          HAL_UART_Transmit(&huart2, location_g, sizeof(location_g) - 1, 200);
        } else if (location == 3) {
          HAL_UART_Transmit(&huart2, location_o, sizeof(location_o) - 1, 200);
        } else if (location == 4) {
          HAL_UART_Transmit(&huart2, location_d, sizeof(location_d) - 1, 200);
        } else if (location == 5) {
          HAL_UART_Transmit(&huart2, location_b, sizeof(location_b) - 1, 200);
        }
        HAL_UART_Transmit(&huart2, town_map2, sizeof(town_map2) - 1, 200);

        if (char_selected == 1) {
          HAL_UART_Transmit(&huart2, inv_charm, sizeof(inv_charm) - 1, 200);
          if (charm == 1) HAL_UART_Transmit(&huart2, inv_disp_1, sizeof(inv_disp_1) - 1, 200);
          else if (charm == 2) HAL_UART_Transmit(&huart2, inv_disp_2, sizeof(inv_disp_2) - 1, 200);
          else HAL_UART_Transmit(&huart2, inv_disp_0, sizeof(inv_disp_0) - 1, 200);
        } else if (char_selected == 2) {
          HAL_UART_Transmit(&huart2, inv_dynamite, sizeof(inv_dynamite) - 1, 200);
          if (dynamite == 1) HAL_UART_Transmit(&huart2, inv_disp_1, sizeof(inv_disp_1) - 1, 200);
          else HAL_UART_Transmit(&huart2, inv_disp_0, sizeof(inv_disp_0) - 1, 200);
        } else if (char_selected == 3) {
          HAL_UART_Transmit(&huart2, inv_deputy, sizeof(inv_deputy) - 1, 200);
          if (deputies == 1) HAL_UART_Transmit(&huart2, inv_disp_1, sizeof(inv_disp_1) - 1, 200);
          else if (deputies == 2) HAL_UART_Transmit(&huart2, inv_disp_2, sizeof(inv_disp_2) - 1, 200);
          else HAL_UART_Transmit(&huart2, inv_disp_0, sizeof(inv_disp_0) - 1, 200);
        }

        HAL_UART_Transmit(&huart2, inv_time, sizeof(inv_time) - 1, 200);
        if (time == 0) HAL_UART_Transmit(&huart2, inv_disp_0, sizeof(inv_disp_0) - 1, 200);
        else if (time == 1) HAL_UART_Transmit(&huart2, inv_disp_1, sizeof(inv_disp_1) - 1, 200);
        else if (time == 2) HAL_UART_Transmit(&huart2, inv_disp_2, sizeof(inv_disp_2) - 1, 200);
        else if (time == 3) HAL_UART_Transmit(&huart2, inv_disp_3, sizeof(inv_disp_3) - 1, 200);
        else if (time == 4) HAL_UART_Transmit(&huart2, inv_disp_4, sizeof(inv_disp_4) - 1, 200);
        else if (time == 5) HAL_UART_Transmit(&huart2, inv_disp_5, sizeof(inv_disp_5) - 1, 200);
        else if (time == 6) HAL_UART_Transmit(&huart2, inv_disp_6, sizeof(inv_disp_6) - 1, 200);
        else if (time == 7) HAL_UART_Transmit(&huart2, inv_disp_7, sizeof(inv_disp_7) - 1, 200);
        else if (time == 8) HAL_UART_Transmit(&huart2, inv_disp_8, sizeof(inv_disp_8) - 1, 200);
        else HAL_UART_Transmit(&huart2, inv_disp_9, sizeof(inv_disp_9) - 1, 200);

        HAL_UART_Transmit(&huart2, inv_time_allow, sizeof(inv_time_allow) - 1, 200);
        if (T == 5) HAL_UART_Transmit(&huart2, inv_disp_5, sizeof(inv_disp_5) - 1, 200);
        else if (T == 7) HAL_UART_Transmit(&huart2, inv_disp_7, sizeof(inv_disp_7) - 1, 200);
        else if (T == 9) HAL_UART_Transmit(&huart2, inv_disp_9, sizeof(inv_disp_9) - 1, 200);

        currentState = town;
        promptSent = 0;
        break;

      /* Combat & Final Showdown */
      case shootOut:
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, shootout_intro, sizeof(shootout_intro) - 1, 200);
          if (deputies > 0) {
            HAL_UART_Transmit(&huart2, ask_deputy, sizeof(ask_deputy) - 1, 200);
          } else if (dynamite > 0) {
            HAL_UART_Transmit(&huart2, ask_dynamite, sizeof(ask_dynamite) - 1, 200);
          } else {
            HAL_UART_Transmit(&huart2, draw, sizeof(draw) - 1, 200);
          }
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (deputies > 0 && rx_buff[0] == 'y') {
            var_decrease(&deputies);
            HAL_UART_Transmit(&huart2, one_less_deputy, sizeof(one_less_deputy) - 1, 200);
            currentState = town;
            promptSent = 0;
          } else if (dynamite > 0 && rx_buff[0] == 'y') {
            var_decrease(&dynamite);
            HAL_UART_Transmit(&huart2, go_boom, sizeof(go_boom) - 1, 200);
            currentState = town;
            promptSent = 0;
          } else {
            uint8_t roll = rand() % 100;
            if (roll < win_chance) {
              HAL_UART_Transmit(&huart2, shootout_success, sizeof(shootout_success) - 1, 200);
              currentState = town;
            } else {
              HAL_UART_Transmit(&huart2, shootout_fail, sizeof(shootout_fail) - 1, 200);
              currentState = GameOver;
            }
            promptSent = 0;
          }
        }
        break;

      case finalShowdown:
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, final_shootout_intro, sizeof(final_shootout_intro) - 1, 200);
          if (deputies > 0) {
            HAL_UART_Transmit(&huart2, ask_deputy, sizeof(ask_deputy) - 1, 200);
          } else if (dynamite > 0) {
            HAL_UART_Transmit(&huart2, ask_dynamite, sizeof(ask_dynamite) - 1, 200);
          } else {
            HAL_UART_Transmit(&huart2, draw, sizeof(draw) - 1, 200);
          }
          promptSent = 1;
        }
        if (dataAvail) {
          dataAvail = 0;
          if (deputies > 0 && rx_buff[0] == 'y') {
            var_decrease(&deputies);
            HAL_UART_Transmit(&huart2, final_shootout_deputy, sizeof(final_shootout_deputy) - 1, 200);
            currentState = You_Win;
            promptSent = 0;
          } else if (dynamite > 0 && rx_buff[0] == 'y') {
            var_decrease(&dynamite);
            HAL_UART_Transmit(&huart2, final_shootout_dynamite, sizeof(final_shootout_dynamite) - 1, 200);
            currentState = You_Win;
            promptSent = 0;
          } else {
            uint8_t roll = rand() % 100;
            if (roll < win_chance) {
              HAL_UART_Transmit(&huart2, final_shootout_success, sizeof(final_shootout_success) - 1, 200);
              currentState = You_Win;
            } else {
              HAL_UART_Transmit(&huart2, final_shootout_fail, sizeof(final_shootout_fail) - 1, 200);
              currentState = GameOver;
            }
            promptSent = 0;
          }
        }
        break;

      case GameOver:
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, you_lose_good_daySir, sizeof(you_lose_good_daySir) - 1, 200);
          promptSent = 1;
        }
        break;

      case You_Win:
        if (!promptSent) {
          HAL_UART_Transmit(&huart2, you_win_yay, sizeof(you_win_yay) - 1, 200);
          promptSent = 1;
        }
        break;
    }
  }
}

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 10;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV7;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

static void MX_USART2_UART_Init(void)
{
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
}

static void MX_DMA_Init(void)
{
  __HAL_RCC_DMA1_CLK_ENABLE();
  HAL_NVIC_SetPriority(DMA1_Channel6_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel6_IRQn);
  HAL_NVIC_SetPriority(DMA1_Channel7_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel7_IRQn);
}

static void MX_GPIO_Init(void)
{
  
